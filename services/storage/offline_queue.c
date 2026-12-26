/**
 * @file    offline_queue.c
 * @brief   基于外部 NOR Flash 的掉电安全传感数据离线环形缓存队列实现
 */
#include "offline_queue.h"
#include <stddef.h>
#include <string.h>

/* ==================== 64 字节固定槽位序列化布局 ==================== */

#define OFFLINE_SLOT_MAGIC       0x4641524DUL /**< 槽位魔数 "FARM" */
#define OFFLINE_CRC_DATA_LEN     36U          /**< 参与 CRC-16 校验的头部+负载长度（字节 0..35） */
#define OFFLINE_CRC_OFFSET       36U          /**< CRC-16 存放偏移（2 字节小端） */
#define OFFLINE_ACK_FLAG_OFFSET  38U          /**< 已补传提交标志偏移（0xFF=待补传，0x00=已补传） */
#define OFFLINE_ACK_PENDING      0xFFU        /**< 槽位尚未补传标志 */
#define OFFLINE_ACK_COMMITTED    0x00U        /**< 槽位已补传提交标志 */

static offline_flash_ops_t s_ops;    /**< 底层 Flash 操作回调表 */
static uint32_t s_base_addr = 0UL;   /**< 队列在 Flash 中的起始字节地址 */
static uint16_t s_sector_count = 0U; /**< 队列占用的 4 KB 扇区总数 */
static uint16_t s_total_slots = 0U;  /**< 队列总槽位数（s_sector_count * 64） */
static uint16_t s_write_slot = 0U;   /**< 下一次追加写入的目标槽位索引 */
static uint16_t s_read_slot = 0U;    /**< 当前最旧待补传记录的槽位索引 */
static uint16_t s_pending_count = 0U;/**< 当前积压待补传记录条数 */
static uint32_t s_next_seq = 1UL;    /**< 单调递增记录序号（用于掉电恢复顺序重建） */
static uint8_t s_ready = 0U;         /**< 队列初始化就绪标志（1：就绪，0：未初始化） */

/* ==================== 内部辅助：小端编解码与 CRC-16 ==================== */

/**
 * @brief  计算 CRC-16/CCITT-FALSE 校验值（多项式 0x1021，初值 0xFFFF）
 * @param[in] buf 待校验字节数组指针
 * @param[in] len 字节长度
 * @return 16 位 CRC 校验码
 */
static uint16_t offline_crc16(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFFU;
    uint16_t i;

    for (i = 0U; i < len; i++)
    {
        uint8_t bit;
        crc ^= (uint16_t)((uint16_t)buf[i] << 8);
        for (bit = 0U; bit < 8U; bit++)
        {
            if ((crc & 0x8000U) != 0U)
            {
                crc = (uint16_t)((crc << 1) ^ 0x1021U);
            }
            else
            {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

/**
 * @brief  按小端序写入 32 位无符号整数到字节缓冲
 * @param[out] dst 目标字节数组（至少 4 字节）
 * @param[in]  val 32 位整数值
 */
static void put_u32_le(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val & 0xFFUL);
    dst[1] = (uint8_t)((val >> 8) & 0xFFUL);
    dst[2] = (uint8_t)((val >> 16) & 0xFFUL);
    dst[3] = (uint8_t)((val >> 24) & 0xFFUL);
}

/**
 * @brief  按小端序从字节缓冲读取 32 位无符号整数
 * @param[in] src 源字节数组（至少 4 字节）
 * @return 解码后的 32 位整数
 */
static uint32_t get_u32_le(const uint8_t *src)
{
    return ((uint32_t)src[0]) |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

/**
 * @brief  按小端序写入 16 位无符号整数到字节缓冲
 * @param[out] dst 目标字节数组（至少 2 字节）
 * @param[in]  val 16 位整数值
 */
static void put_u16_le(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)(val & 0xFFU);
    dst[1] = (uint8_t)((val >> 8) & 0xFFU);
}

/**
 * @brief  按小端序从字节缓冲读取 16 位无符号整数
 * @param[in] src 源字节数组（至少 2 字节）
 * @return 解码后的 16 位整数
 */
static uint16_t get_u16_le(const uint8_t *src)
{
    return (uint16_t)(((uint16_t)src[0]) | ((uint16_t)src[1] << 8));
}

/**
 * @brief  将 32 位 IEEE-754 单精度浮点数按小端字节序写入缓冲
 * @param[out] dst 目标字节数组（至少 4 字节）
 * @param[in]  val 浮点数值
 */
static void put_f32_le(uint8_t *dst, float val)
{
    uint32_t bits = 0UL;
    memcpy(&bits, &val, sizeof(bits));
    put_u32_le(dst, bits);
}

/**
 * @brief  按小端字节序解码 32 位 IEEE-754 单精度浮点数
 * @param[in] src 源字节数组（至少 4 字节）
 * @return 解码后的浮点数值
 */
static float get_f32_le(const uint8_t *src)
{
    uint32_t bits = get_u32_le(src);
    float val = 0.0f;
    memcpy(&val, &bits, sizeof(val));
    return val;
}

/**
 * @brief  计算指定槽位号对应的 Flash 物理字节地址
 * @param[in] slot 槽位编号（0 ~ s_total_slots - 1）
 * @return Flash 绝对字节地址
 */
static uint32_t slot_to_addr(uint16_t slot)
{
    return s_base_addr + ((uint32_t)slot * (uint32_t)OFFLINE_QUEUE_SLOT_SIZE);
}

/**
 * @brief  检查 64 字节槽位是否全为 0xFF（处于可编程的已擦除状态）
 * @param[in] raw 64 字节槽位原始数据
 * @retval 1 全为 0xFF（干净可写）
 * @retval 0 存在非 0xFF 字节
 */
static uint8_t slot_is_erased(const uint8_t *raw)
{
    uint16_t i;

    for (i = 0U; i < OFFLINE_QUEUE_SLOT_SIZE; i++)
    {
        if (raw[i] != 0xFFU)
        {
            return 0U;
        }
    }
    return 1U;
}

/**
 * @brief  将传感器数据与序号打包为 64 字节 Flash 槽位图像
 * @param[in]  seq  单调递增序号
 * @param[in]  data 传感器数据结构体指针
 * @param[out] raw  64 字节输出缓冲区
 */
static void encode_slot(uint32_t seq, const sensor_data_t *data, uint8_t *raw)
{
    uint16_t crc;

    memset(raw, 0xFF, OFFLINE_QUEUE_SLOT_SIZE);
    put_u32_le(&raw[0], OFFLINE_SLOT_MAGIC);
    put_u32_le(&raw[4], seq);
    put_f32_le(&raw[8], data->air_temp);
    put_f32_le(&raw[12], data->air_humi);
    put_f32_le(&raw[16], data->soil_humi);
    put_f32_le(&raw[20], data->light);
    put_f32_le(&raw[24], data->ph);
    put_u16_le(&raw[28], data->co2);
    put_u32_le(&raw[30], data->timestamp);
    raw[34] = (uint8_t)(data->health_mask & SENSOR_HEALTH_ALL);
    raw[35] = 1U;

    crc = offline_crc16(raw, OFFLINE_CRC_DATA_LEN);
    put_u16_le(&raw[OFFLINE_CRC_OFFSET], crc);
    raw[OFFLINE_ACK_FLAG_OFFSET] = OFFLINE_ACK_PENDING;
}

/**
 * @brief  校验并解码 64 字节 Flash 槽位图像
 * @param[in]  raw        64 字节槽位原始数据
 * @param[out] out_seq    记录序号输出指针（可为 NULL）
 * @param[out] out_ack    ack_flag 输出指针（可为 NULL）
 * @param[out] out_data   传感器数据输出指针（可为 NULL）
 * @retval 1 魔数、序号与 CRC-16 全部校验通过
 * @retval 0 空槽位或数据损坏
 */
static uint8_t decode_slot(const uint8_t *raw, uint32_t *out_seq, uint8_t *out_ack,
                           sensor_data_t *out_data)
{
    uint32_t magic;
    uint32_t seq;
    uint16_t stored_crc;
    uint16_t calc_crc;

    magic = get_u32_le(&raw[0]);
    if (magic != OFFLINE_SLOT_MAGIC)
    {
        return 0U;
    }

    seq = get_u32_le(&raw[4]);
    if (seq == 0UL || seq == 0xFFFFFFFFUL)
    {
        return 0U;
    }

    stored_crc = get_u16_le(&raw[OFFLINE_CRC_OFFSET]);
    calc_crc = offline_crc16(raw, OFFLINE_CRC_DATA_LEN);
    if (stored_crc != calc_crc)
    {
        return 0U;
    }

    if (out_seq != NULL)
    {
        *out_seq = seq;
    }
    if (out_ack != NULL)
    {
        *out_ack = raw[OFFLINE_ACK_FLAG_OFFSET];
    }
    if (out_data != NULL)
    {
        memset(out_data, 0, sizeof(*out_data));
        out_data->air_temp = get_f32_le(&raw[8]);
        out_data->air_humi = get_f32_le(&raw[12]);
        out_data->soil_humi = get_f32_le(&raw[16]);
        out_data->light = get_f32_le(&raw[20]);
        out_data->ph = get_f32_le(&raw[24]);
        out_data->co2 = get_u16_le(&raw[28]);
        out_data->timestamp = get_u32_le(&raw[30]);
        out_data->health_mask = (uint8_t)(raw[34] & SENSOR_HEALTH_ALL);
        out_data->data_valid = (raw[35] != 0U) ? 1U : 0U;
    }
    return 1U;
}

/**
 * @brief  擦除指定扇区并同步扣减被覆盖的未补传计数及更新读指针
 * @param[in] sector_idx 待擦除的扇区相对索引（0 ~ s_sector_count - 1）
 * @retval OFFLINE_QUEUE_EOK 擦除成功
 * @retval OFFLINE_QUEUE_EIO 底层 Flash 读或擦除失败
 */
static uint8_t erase_sector_and_reclaim(uint16_t sector_idx)
{
    uint16_t start_slot = (uint16_t)(sector_idx * OFFLINE_QUEUE_SLOTS_PER_SECTOR);
    uint16_t end_slot = (uint16_t)(start_slot + OFFLINE_QUEUE_SLOTS_PER_SECTOR);
    uint16_t slot;
    uint16_t dropped = 0U;
    uint8_t raw[OFFLINE_QUEUE_SLOT_SIZE];

    /* 先统计该扇区中尚未补传的旧记录数（环形写满覆盖最旧扇区场景） */
    for (slot = start_slot; slot < end_slot; slot++)
    {
        uint8_t ack = 0U;
        if (s_ops.read(slot_to_addr(slot), raw, OFFLINE_QUEUE_SLOT_SIZE) != 0U)
        {
            return OFFLINE_QUEUE_EIO;
        }
        if (decode_slot(raw, NULL, &ack, NULL) && ack == OFFLINE_ACK_PENDING)
        {
            dropped++;
        }
    }

    if (s_ops.erase_sector(slot_to_addr(start_slot)) != 0U)
    {
        return OFFLINE_QUEUE_EIO;
    }

    if (dropped > 0U)
    {
        s_pending_count = (s_pending_count > dropped) ? (uint16_t)(s_pending_count - dropped) : 0U;
    }

    /* 若读指针正落在刚擦除的扇区内，将其推至下一扇区起始位置 */
    if (s_read_slot >= start_slot && s_read_slot < end_slot)
    {
        s_read_slot = (uint16_t)(end_slot % s_total_slots);
    }

    return OFFLINE_QUEUE_EOK;
}

/* ==================== 对外接口实现 ==================== */

uint8_t offline_queue_init(const offline_flash_ops_t *ops, uint32_t base_addr, uint16_t sector_count)
{
    uint16_t slot;
    uint8_t has_any = 0U;
    uint32_t max_seq = 0UL;
    uint16_t max_slot = 0U;
    uint8_t has_pending = 0U;
    uint32_t min_pending_seq = 0xFFFFFFFFUL;
    uint16_t min_pending_slot = 0U;
    uint16_t pending_cnt = 0U;
    uint8_t raw[OFFLINE_QUEUE_SLOT_SIZE];

    s_ready = 0U;

    if (ops == NULL || ops->read == NULL || ops->write == NULL || ops->erase_sector == NULL)
    {
        return OFFLINE_QUEUE_EINVAL;
    }
    if ((base_addr % OFFLINE_QUEUE_SECTOR_SIZE) != 0UL || sector_count < 2U ||
        sector_count > 512U)
    {
        return OFFLINE_QUEUE_EINVAL;
    }

    s_ops = *ops;
    s_base_addr = base_addr;
    s_sector_count = sector_count;
    s_total_slots = (uint16_t)(sector_count * OFFLINE_QUEUE_SLOTS_PER_SECTOR);

    /* 全量扫描各槽位，按单调递增序号重建读写指针（完全无需独立元数据扇区） */
    for (slot = 0U; slot < s_total_slots; slot++)
    {
        uint32_t seq = 0UL;
        uint8_t ack = 0U;

        if (s_ops.read(slot_to_addr(slot), raw, OFFLINE_QUEUE_SLOT_SIZE) != 0U)
        {
            return OFFLINE_QUEUE_EIO;
        }

        if (!decode_slot(raw, &seq, &ack, NULL))
        {
            continue;
        }

        if (!has_any || seq > max_seq)
        {
            has_any = 1U;
            max_seq = seq;
            max_slot = slot;
        }

        if (ack == OFFLINE_ACK_PENDING)
        {
            pending_cnt++;
            if (!has_pending || seq < min_pending_seq)
            {
                has_pending = 1U;
                min_pending_seq = seq;
                min_pending_slot = slot;
            }
        }
    }

    if (!has_any)
    {
        s_next_seq = 1UL;
        s_write_slot = 0U;
        s_read_slot = 0U;
        s_pending_count = 0U;
    }
    else
    {
        s_next_seq = max_seq + 1UL;
        s_write_slot = (uint16_t)((max_slot + 1U) % s_total_slots);
        s_pending_count = pending_cnt;
        s_read_slot = has_pending ? min_pending_slot : s_write_slot;
    }

    s_ready = 1U;
    return OFFLINE_QUEUE_EOK;
}

uint8_t offline_queue_push(const sensor_data_t *data)
{
    uint8_t raw[OFFLINE_QUEUE_SLOT_SIZE];
    uint16_t probes = 0U;

    if (!s_ready || data == NULL || !data->data_valid)
    {
        return OFFLINE_QUEUE_EINVAL;
    }

    /* 定位干净可写槽位：遇到扇区首槽位直接擦除新扇区；遇到断电半写脏槽则安全跳过 */
    while (probes < s_total_slots)
    {
        if ((s_write_slot % OFFLINE_QUEUE_SLOTS_PER_SECTOR) == 0U)
        {
            uint16_t sec_idx = (uint16_t)(s_write_slot / OFFLINE_QUEUE_SLOTS_PER_SECTOR);
            if (erase_sector_and_reclaim(sec_idx) != OFFLINE_QUEUE_EOK)
            {
                return OFFLINE_QUEUE_EIO;
            }
            break;
        }

        if (s_ops.read(slot_to_addr(s_write_slot), raw, OFFLINE_QUEUE_SLOT_SIZE) != 0U)
        {
            return OFFLINE_QUEUE_EIO;
        }
        if (slot_is_erased(raw))
        {
            break;
        }

        s_write_slot = (uint16_t)((s_write_slot + 1U) % s_total_slots);
        probes++;
    }

    encode_slot(s_next_seq, data, raw);
    if (s_ops.write(slot_to_addr(s_write_slot), raw, OFFLINE_QUEUE_SLOT_SIZE) != 0U)
    {
        return OFFLINE_QUEUE_EIO;
    }

    if (s_pending_count == 0U)
    {
        s_read_slot = s_write_slot;
    }

    s_write_slot = (uint16_t)((s_write_slot + 1U) % s_total_slots);
    s_next_seq++;
    if (s_next_seq == 0UL || s_next_seq == 0xFFFFFFFFUL)
    {
        s_next_seq = 1UL;
    }
    s_pending_count++;

    return OFFLINE_QUEUE_EOK;
}

uint8_t offline_queue_peek(sensor_data_t *out_data)
{
    uint8_t raw[OFFLINE_QUEUE_SLOT_SIZE];
    uint16_t scanned = 0U;

    if (!s_ready || out_data == NULL)
    {
        return OFFLINE_QUEUE_EINVAL;
    }
    if (s_pending_count == 0U)
    {
        return OFFLINE_QUEUE_EMPTY;
    }

    while (scanned < s_total_slots)
    {
        uint8_t ack = 0U;

        if (s_ops.read(slot_to_addr(s_read_slot), raw, OFFLINE_QUEUE_SLOT_SIZE) != 0U)
        {
            return OFFLINE_QUEUE_EIO;
        }
        if (decode_slot(raw, NULL, &ack, out_data) && ack == OFFLINE_ACK_PENDING)
        {
            return OFFLINE_QUEUE_EOK;
        }

        s_read_slot = (uint16_t)((s_read_slot + 1U) % s_total_slots);
        scanned++;
    }

    s_pending_count = 0U;
    return OFFLINE_QUEUE_EMPTY;
}

uint8_t offline_queue_pop(void)
{
    sensor_data_t dummy;
    uint8_t committed = OFFLINE_ACK_COMMITTED;
    uint8_t ret;

    if (!s_ready)
    {
        return OFFLINE_QUEUE_EINVAL;
    }

    ret = offline_queue_peek(&dummy);
    if (ret != OFFLINE_QUEUE_EOK)
    {
        return ret;
    }

    /* 利用 NOR Flash 1->0 特性原地单字节标记已补传，无需擦除扇区 */
    if (s_ops.write(slot_to_addr(s_read_slot) + OFFLINE_ACK_FLAG_OFFSET, &committed, 1U) != 0U)
    {
        return OFFLINE_QUEUE_EIO;
    }

    s_read_slot = (uint16_t)((s_read_slot + 1U) % s_total_slots);
    if (s_pending_count > 0U)
    {
        s_pending_count--;
    }
    return OFFLINE_QUEUE_EOK;
}

uint8_t offline_queue_clear(void)
{
    uint16_t sec;

    if (!s_ready)
    {
        return OFFLINE_QUEUE_EINVAL;
    }

    for (sec = 0U; sec < s_sector_count; sec++)
    {
        uint32_t addr = s_base_addr + ((uint32_t)sec * (uint32_t)OFFLINE_QUEUE_SECTOR_SIZE);
        if (s_ops.erase_sector(addr) != 0U)
        {
            return OFFLINE_QUEUE_EIO;
        }
    }

    s_write_slot = 0U;
    s_read_slot = 0U;
    s_pending_count = 0U;
    s_next_seq = 1UL;
    return OFFLINE_QUEUE_EOK;
}

uint16_t offline_queue_count(void)
{
    return s_ready ? s_pending_count : 0U;
}

uint8_t offline_queue_is_ready(void)
{
    return s_ready;
}
