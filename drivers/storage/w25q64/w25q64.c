/**
 * @file    w25q64.c
 * @brief   Winbond W25Q64FV (8 MB) SPI NOR Flash 协议与存储操作实现（解耦至 w25q64_spi）
 */
#include "w25q64.h"
#include "delay.h"
#include "iwdg.h"
#include "w25q64_spi.h"
#include <stddef.h>

/* ==================== W25Q64FV 标准 SPI 指令集（§6.2.2） ==================== */

#define W25Q64_CMD_WRITE_ENABLE           0x06U /**< 写使能（置位 WEL，§6.2.6） */
#define W25Q64_CMD_VOLATILE_SR_WRITE_EN   0x50U /**< 易失性状态寄存器写使能（§6.2.7） */
#define W25Q64_CMD_WRITE_STATUS_REG       0x01U /**< 写状态寄存器 1/2（§6.2.10） */
#define W25Q64_CMD_READ_STATUS_REG1       0x05U /**< 读状态寄存器 1（§6.2.9） */
#define W25Q64_CMD_READ_STATUS_REG2       0x35U /**< 读状态寄存器 2（§6.2.9） */
#define W25Q64_CMD_PAGE_PROGRAM           0x02U /**< 页编程，最多 256 B（§6.2.20） */
#define W25Q64_CMD_SECTOR_ERASE_4K        0x20U /**< 4 KB 扇区擦除（§6.2.22） */
#define W25Q64_CMD_READ_DATA              0x03U /**< 标准读数据，最高 50 MHz（§6.2.11） */
#define W25Q64_CMD_MFR_DEV_ID             0x90U /**< 读厂商/设备 ID（§6.2.30） */
#define W25Q64_CMD_JEDEC_ID               0x9FU /**< 读 24 位 JEDEC ID（§6.2.34） */
#define W25Q64_CMD_RELEASE_POWER_DOWN     0xABU /**< 唤醒低功耗模式（§6.2.29） */
#define W25Q64_CMD_ENABLE_RESET           0x66U /**< 使能软复位（§6.2.43） */
#define W25Q64_CMD_RESET_DEVICE           0x99U /**< 执行软复位（§6.2.43） */

/* ==================== 状态寄存器位定义（§6.1 / Figure 4a-4b） ==================== */

#define W25Q64_SR1_BUSY_MASK              0x01U /**< SR1 bit0：BUSY 擦写忙标志 */
#define W25Q64_SR1_WEL_MASK               0x02U /**< SR1 bit1：WEL 写使能锁存位 */
#define W25Q64_SR1_PROTECT_MASK           0x7CU /**< SR1 bits[6:2]：SEC/TB/BP2/BP1/BP0 块保护位 */
#define W25Q64_SR2_CMP_MASK               0x40U /**< SR2 bit6：CMP 互补块保护位 */

/* ==================== 规格书时序与超时常量（§7.3 / §7.6） ==================== */

#define W25Q64_POWERUP_DELAY_MS           10U   /**< 上电等待时间（规格书 tPUW min 5 ms） */
#define W25Q64_PAGE_PROG_TIMEOUT_MS       50U   /**< 单页编程最大忙等待超时（规格书 tPP max 3 ms） */
#define W25Q64_SECTOR_ERASE_TIMEOUT_MS    800U  /**< 4 KB 扇区擦除最大忙等待超时（规格书 tSE max 400 ms） */

static uint8_t s_w25q64_ready = 0U;         /**< 芯片初始化与身份校验通过标志 */
static uint32_t s_last_jedec_id = 0UL;      /**< 最近一次初始化读到的 24 位 JEDEC ID */
static uint16_t s_last_mfr_dev_id = 0U;     /**< 最近一次初始化读到的 16 位厂商/设备 ID */

/* ==================== 内部辅助：状态寄存器、写使能与写保护解除 ==================== */

/**
 * @brief  发送单字节控制指令（如 0x06 / 0x50 / 0xAB / 0x66 / 0x99）
 * @param[in] cmd 单字节指令码
 * @retval W25Q64_EOK      发送成功
 * @retval W25Q64_ETIMEOUT SPI 通信超时
 */
static uint8_t w25q64_send_simple_cmd(uint8_t cmd)
{
    uint8_t ret;

    w25q64_spi_start();
    ret = w25q64_spi_transfer_byte(cmd, NULL);
    w25q64_spi_stop();
    return (ret == SPI_EOK) ? W25Q64_EOK : W25Q64_ETIMEOUT;
}

/**
 * @brief  读取指定状态寄存器（0x05 对应 SR1，0x35 对应 SR2）
 * @param[in]  cmd 读状态寄存器指令码
 * @param[out] val 状态寄存器值输出指针
 * @retval W25Q64_EOK      读取成功
 * @retval W25Q64_ETIMEOUT SPI 通信超时
 */
static uint8_t w25q64_read_status_reg(uint8_t cmd, uint8_t *val)
{
    uint8_t ret;
    uint8_t rx = 0xFFU;

    w25q64_spi_start();
    ret = w25q64_spi_transfer_byte(cmd, NULL);
    if (ret == SPI_EOK)
    {
        ret = w25q64_spi_transfer_byte(0xFFU, &rx);
    }
    w25q64_spi_stop();

    if (ret != SPI_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    *val = rx;
    return W25Q64_EOK;
}

/**
 * @brief  轮询状态寄存器 1 直到 BUSY 位清零（期间定时喂狗防止看门狗复位）
 * @param[in] timeout_ms 最大等待时间（毫秒）
 * @retval W25Q64_EOK      芯片已空闲
 * @retval W25Q64_ETIMEOUT 等待超时或 SPI 通信超时
 */
static uint8_t w25q64_wait_busy(uint32_t timeout_ms)
{
    uint32_t start = get_ms();
    uint8_t sr1 = W25Q64_SR1_BUSY_MASK;

    while (1)
    {
        if (w25q64_read_status_reg(W25Q64_CMD_READ_STATUS_REG1, &sr1) != W25Q64_EOK)
        {
            return W25Q64_ETIMEOUT;
        }
        if ((sr1 & W25Q64_SR1_BUSY_MASK) == 0U)
        {
            return W25Q64_EOK;
        }
        if ((uint32_t)(get_ms() - start) >= timeout_ms)
        {
            return W25Q64_ETIMEOUT;
        }
        iwdg_feed();
        delay_ms(1);
    }
}

/**
 * @brief  发送写使能指令（0x06）并回读 SR1 确认 WEL 位已置 1（§6.2.6）
 * @retval W25Q64_EOK      写使能成功
 * @retval W25Q64_ERROR    回读 WEL 位仍为 0（可能芯片异常或受写保护）
 * @retval W25Q64_ETIMEOUT SPI 通信或忙等待超时
 */
static uint8_t w25q64_write_enable(void)
{
    uint8_t sr1 = 0U;

    if (w25q64_wait_busy(W25Q64_PAGE_PROG_TIMEOUT_MS) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    if (w25q64_send_simple_cmd(W25Q64_CMD_WRITE_ENABLE) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    if (w25q64_read_status_reg(W25Q64_CMD_READ_STATUS_REG1, &sr1) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    return ((sr1 & W25Q64_SR1_WEL_MASK) != 0U) ? W25Q64_EOK : W25Q64_ERROR;
}

/**
 * @brief  校验 24 位 JEDEC ID 是否属于 Winbond W25Q64 系列（§6.2.1）
 * @param[in] jedec_id 待校验的 24 位 JEDEC ID
 * @retval 1 合法的 W25Q64 JEDEC ID
 * @retval 0 非法或未知芯片 ID
 */
static uint8_t w25q64_is_valid_jedec(uint32_t jedec_id)
{
    return (jedec_id == W25Q64_JEDEC_ID_SPI ||
            jedec_id == W25Q64_JEDEC_ID_QPI ||
            jedec_id == W25Q64_JEDEC_ID_JVIM) ? 1U : 0U;
}

/**
 * @brief  若芯片状态寄存器开启了块写保护（BP2..0/TB/SEC/CMP），则用易失性方式临时清除（§6.2.7/§6.2.10）
 * @retval W25Q64_EOK      无需清除或清除完成
 * @retval W25Q64_ETIMEOUT SPI 通信超时
 */
static uint8_t w25q64_clear_block_protect(void)
{
    uint8_t sr1 = 0U;
    uint8_t sr2 = 0U;
    uint8_t cmd[3];
    uint8_t ret;

    if (w25q64_read_status_reg(W25Q64_CMD_READ_STATUS_REG1, &sr1) != W25Q64_EOK ||
        w25q64_read_status_reg(W25Q64_CMD_READ_STATUS_REG2, &sr2) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }

    if ((sr1 & W25Q64_SR1_PROTECT_MASK) == 0U && (sr2 & W25Q64_SR2_CMP_MASK) == 0U)
    {
        return W25Q64_EOK;
    }

    /* 使用 0x50 易失性写使能：不损耗非易失性状态寄存器寿命，且无需等待 tW */
    if (w25q64_send_simple_cmd(W25Q64_CMD_VOLATILE_SR_WRITE_EN) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }

    cmd[0] = W25Q64_CMD_WRITE_STATUS_REG;
    cmd[1] = (uint8_t)(sr1 & (uint8_t)(~W25Q64_SR1_PROTECT_MASK));
    cmd[2] = (uint8_t)(sr2 & (uint8_t)(~W25Q64_SR2_CMP_MASK));

    w25q64_spi_start();
    ret = w25q64_spi_transfer_buf(cmd, NULL, 3U);
    w25q64_spi_stop();
    delay_us(10);

    return (ret == SPI_EOK) ? W25Q64_EOK : W25Q64_ETIMEOUT;
}

/**
 * @brief  执行单页内的页编程（0x02），调用方须保证不跨越 256 字节页边界（§6.2.20）
 * @param[in] addr 页内起始地址
 * @param[in] buf  待写入数据指针
 * @param[in] len  写入长度（1 ~ 256 字节）
 * @retval W25Q64_EOK      写入完成
 * @retval W25Q64_ERROR    写使能 WEL 未置位
 * @retval W25Q64_ETIMEOUT 通信或忙等待超时
 */
static uint8_t w25q64_page_program(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    uint8_t cmd[4];
    uint8_t ret;

    ret = w25q64_write_enable();
    if (ret != W25Q64_EOK)
    {
        return ret;
    }

    cmd[0] = W25Q64_CMD_PAGE_PROGRAM;
    cmd[1] = (uint8_t)((addr >> 16) & 0xFFU);
    cmd[2] = (uint8_t)((addr >> 8) & 0xFFU);
    cmd[3] = (uint8_t)(addr & 0xFFU);

    w25q64_spi_start();
    ret = w25q64_spi_transfer_buf(cmd, NULL, 4U);
    if (ret == SPI_EOK)
    {
        ret = w25q64_spi_transfer_buf(buf, NULL, len);
    }
    w25q64_spi_stop();

    if (ret != SPI_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    return w25q64_wait_busy(W25Q64_PAGE_PROG_TIMEOUT_MS);
}

/* ==================== 对外接口实现 ==================== */

uint8_t w25q64_init(void)
{
    uint32_t jedec_id = 0UL;
    uint16_t mfr_dev_id = 0U;
    uint8_t ret;

    s_w25q64_ready = 0U;
    s_last_jedec_id = 0UL;
    s_last_mfr_dev_id = 0U;

    /* 1. 初始化底层硬件 SPI1 与片选 GPIO */
    w25q64_spi_init();

    /* 2. 等待芯片上电稳定（规格书 §7.3 tPUW >= 5 ms） */
    delay_ms(W25Q64_POWERUP_DELAY_MS);

    /* 3. 先直接读取 JEDEC ID (0x9F)；若芯片处于休眠/异常态再执行唤醒与软复位重读 */
    ret = w25q64_read_jedec_id(&jedec_id);
    if (ret != W25Q64_EOK)
    {
        return ret;
    }

    if (!w25q64_is_valid_jedec(jedec_id))
    {
        ret = w25q64_send_simple_cmd(W25Q64_CMD_RELEASE_POWER_DOWN);
        if (ret != W25Q64_EOK)
        {
            return ret;
        }
        delay_us(20);

        ret = w25q64_send_simple_cmd(W25Q64_CMD_ENABLE_RESET);
        if (ret == W25Q64_EOK)
        {
            ret = w25q64_send_simple_cmd(W25Q64_CMD_RESET_DEVICE);
        }
        if (ret != W25Q64_EOK)
        {
            return ret;
        }
        delay_ms(1);

        ret = w25q64_read_jedec_id(&jedec_id);
        if (ret != W25Q64_EOK)
        {
            return ret;
        }
    }
    s_last_jedec_id = jedec_id;

    ret = w25q64_read_mfr_dev_id(&mfr_dev_id);
    if (ret == W25Q64_EOK)
    {
        s_last_mfr_dev_id = mfr_dev_id;
    }

    if (!w25q64_is_valid_jedec(jedec_id))
    {
        return W25Q64_ERROR;
    }

    /* 4. 确保芯片处于空闲态且无块写保护 */
    ret = w25q64_wait_busy(W25Q64_PAGE_PROG_TIMEOUT_MS);
    if (ret != W25Q64_EOK)
    {
        return ret;
    }
    ret = w25q64_clear_block_protect();
    if (ret != W25Q64_EOK)
    {
        return ret;
    }

    s_w25q64_ready = 1U;
    return W25Q64_EOK;
}

uint8_t w25q64_is_ready(void)
{
    return s_w25q64_ready;
}

uint32_t w25q64_get_last_jedec_id(void)
{
    return s_last_jedec_id;
}

uint16_t w25q64_get_last_mfr_dev_id(void)
{
    return s_last_mfr_dev_id;
}

uint8_t w25q64_read_jedec_id(uint32_t *jedec_id)
{
    uint8_t rx[3] = {0U, 0U, 0U};
    uint8_t ret;

    if (jedec_id == NULL)
    {
        return W25Q64_EINVAL;
    }

    w25q64_spi_start();
    ret = w25q64_spi_transfer_byte(W25Q64_CMD_JEDEC_ID, NULL);
    if (ret == SPI_EOK)
    {
        ret = w25q64_spi_transfer_buf(NULL, rx, 3U);
    }
    w25q64_spi_stop();

    if (ret != SPI_EOK)
    {
        return W25Q64_ETIMEOUT;
    }

    *jedec_id = ((uint32_t)rx[0] << 16) | ((uint32_t)rx[1] << 8) | (uint32_t)rx[2];
    return W25Q64_EOK;
}

uint8_t w25q64_read_mfr_dev_id(uint16_t *mfr_dev_id)
{
    uint8_t cmd[4];
    uint8_t rx[2] = {0U, 0U};
    uint8_t ret;

    if (mfr_dev_id == NULL)
    {
        return W25Q64_EINVAL;
    }

    cmd[0] = W25Q64_CMD_MFR_DEV_ID;
    cmd[1] = 0x00U;
    cmd[2] = 0x00U;
    cmd[3] = 0x00U;

    w25q64_spi_start();
    ret = w25q64_spi_transfer_buf(cmd, NULL, 4U);
    if (ret == SPI_EOK)
    {
        ret = w25q64_spi_transfer_buf(NULL, rx, 2U);
    }
    w25q64_spi_stop();

    if (ret != SPI_EOK)
    {
        return W25Q64_ETIMEOUT;
    }

    *mfr_dev_id = ((uint16_t)rx[0] << 8) | (uint16_t)rx[1];
    return W25Q64_EOK;
}

uint8_t w25q64_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint8_t cmd[4];
    uint8_t ret;

    if (buf == NULL || len == 0UL || addr >= W25Q64_TOTAL_SIZE ||
        len > (W25Q64_TOTAL_SIZE - addr))
    {
        return W25Q64_EINVAL;
    }

    if (w25q64_wait_busy(W25Q64_PAGE_PROG_TIMEOUT_MS) != W25Q64_EOK)
    {
        return W25Q64_ETIMEOUT;
    }

    cmd[0] = W25Q64_CMD_READ_DATA;
    cmd[1] = (uint8_t)((addr >> 16) & 0xFFU);
    cmd[2] = (uint8_t)((addr >> 8) & 0xFFU);
    cmd[3] = (uint8_t)(addr & 0xFFU);

    w25q64_spi_start();
    ret = w25q64_spi_transfer_buf(cmd, NULL, 4U);
    if (ret == SPI_EOK)
    {
        ret = w25q64_spi_transfer_buf(NULL, buf, len);
    }
    w25q64_spi_stop();

    return (ret == SPI_EOK) ? W25Q64_EOK : W25Q64_ETIMEOUT;
}

uint8_t w25q64_erase_sector(uint32_t addr)
{
    uint8_t cmd[4];
    uint8_t ret;
    uint32_t aligned_addr;

    if (addr >= W25Q64_TOTAL_SIZE)
    {
        return W25Q64_EINVAL;
    }

    aligned_addr = addr & ~((uint32_t)W25Q64_SECTOR_SIZE - 1UL);

    ret = w25q64_write_enable();
    if (ret != W25Q64_EOK)
    {
        return ret;
    }

    cmd[0] = W25Q64_CMD_SECTOR_ERASE_4K;
    cmd[1] = (uint8_t)((aligned_addr >> 16) & 0xFFU);
    cmd[2] = (uint8_t)((aligned_addr >> 8) & 0xFFU);
    cmd[3] = (uint8_t)(aligned_addr & 0xFFU);

    w25q64_spi_start();
    ret = w25q64_spi_transfer_buf(cmd, NULL, 4U);
    w25q64_spi_stop();

    if (ret != SPI_EOK)
    {
        return W25Q64_ETIMEOUT;
    }
    return w25q64_wait_busy(W25Q64_SECTOR_ERASE_TIMEOUT_MS);
}

uint8_t w25q64_write(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    uint32_t offset = 0UL;

    if (buf == NULL || len == 0UL || addr >= W25Q64_TOTAL_SIZE ||
        len > (W25Q64_TOTAL_SIZE - addr))
    {
        return W25Q64_EINVAL;
    }

    while (offset < len)
    {
        uint32_t cur_addr = addr + offset;
        uint32_t page_rem = W25Q64_PAGE_SIZE - (cur_addr % W25Q64_PAGE_SIZE);
        uint32_t chunk = ((len - offset) < page_rem) ? (len - offset) : page_rem;
        uint8_t ret = w25q64_page_program(cur_addr, &buf[offset], (uint16_t)chunk);
        if (ret != W25Q64_EOK)
        {
            return ret;
        }
        offset += chunk;
    }

    return W25Q64_EOK;
}
