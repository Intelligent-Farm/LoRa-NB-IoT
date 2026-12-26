/**
 * @file    acquisition.c
 * @brief   采集节点五路传感器表驱动初始化、统一重试与故障隔离采集实现
 */
#include "acquisition.h"
#include "app_config.h"
#include "display.h"
#include "iwdg.h"
#include <stddef.h>

/* ==================== 传感器通道描述符与模块状态 ==================== */

/**
 * @brief  单路传感器采集通道描述符
 */
typedef struct
{
    const char *name;                    /**< OLED 启动界面显示名称 */
    uint8_t (*init)(void);               /**< 传感器初始化函数（返回 0 表示成功） */
    uint8_t (*read)(sensor_data_t *out); /**< 单次读取适配器（成功写回 out 并返回 1，失败返回 0） */
    void (*recover)(void);               /**< 可选总线恢复回调（I2C 通道专用，其余为 NULL） */
    uint8_t health_bit;                  /**< 对应健康位掩码（ACQ_SENSOR_*） */
} sensor_channel_t;

/* 静态全局变量：缓存最新传感器数据与健康状态 */
static sensor_data_t s_sensor_data = {0};
static uint8_t s_health_mask = 0U;
static uint8_t s_poll_temp_valid = 0U; /**< 本轮采集 SHT30 温度是否新鲜有效（供 PH4052 温度补偿） */

/* ==================== 内部辅助：单路读取适配器 ==================== */

/**
 * @brief  BH1750 光照读取适配器（成功时写回 light 字段）
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 读取失败
 */
static uint8_t read_bh1750(sensor_data_t *out)
{
    float lux = 0.0f;

    if (bh1750_measure(&lux) != BH1750_EOK)
    {
        return 0U;
    }
    out->light = lux;
    return 1U;
}

/**
 * @brief  SHT30 空气温湿度读取适配器（成功时写回 air_temp 与 air_humi 字段）
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 读取失败
 */
static uint8_t read_sht30(sensor_data_t *out)
{
    float temp = 0.0f;
    float humi = 0.0f;

    if (sht30_measure(&temp, &humi) != SHT30_EOK)
    {
        return 0U;
    }
    out->air_temp = temp;
    out->air_humi = humi;
    s_poll_temp_valid = 1U;
    return 1U;
}

/**
 * @brief  SH393 土壤湿度读取适配器（成功时写回 soil_humi 字段）
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 读取失败
 */
static uint8_t read_sh393(sensor_data_t *out)
{
    float percent = 0.0f;

    if (sh393_measure(&percent) != SH393_EOK)
    {
        return 0U;
    }
    out->soil_humi = percent;
    return 1U;
}

/**
 * @brief  JW01 二氧化碳读取适配器（成功时写回 co2 字段）
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 读取失败
 */
static uint8_t read_jw01(sensor_data_t *out)
{
    uint16_t ppm = 0U;

    if (jw01_measure(&ppm) != JW01_EOK)
    {
        return 0U;
    }
    out->co2 = ppm;
    return 1U;
}

/**
 * @brief  PH4052 土壤 pH 读取适配器（本轮 SHT30 有效时启用能斯特温度补偿，否则回退 25℃ 基准）
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 读取失败
 */
static uint8_t read_ph4052(sensor_data_t *out)
{
    float ph = 0.0f;
    uint8_t ret;

    if (s_poll_temp_valid)
    {
        ret = ph4052_measure_compensated(out->air_temp, &ph);
    }
    else
    {
        ret = ph4052_measure(&ph);
    }

    if (ret != PH4052_EOK)
    {
        return 0U;
    }
    out->ph = ph;
    return 1U;
}

/* ==================== 静态通道注册表 ==================== */

static const sensor_channel_t k_sensor_channels[] = {
    {"BH1750", bh1750_init, read_bh1750, bh1750_i2c_recover, ACQ_SENSOR_BH1750},
    {"SHT30",  sht30_init,  read_sht30,  sht30_i2c_recover,  ACQ_SENSOR_SHT30},
    {"SH393",  sh393_init,  read_sh393,  NULL,               ACQ_SENSOR_SH393},
    {"JW01",   jw01_init,   read_jw01,   NULL,               ACQ_SENSOR_JW01},
    {"PH4052", ph4052_init, read_ph4052, NULL,               ACQ_SENSOR_PH4052},
};

#define SENSOR_CHANNEL_COUNT (sizeof(k_sensor_channels) / sizeof(k_sensor_channels[0]))

/* ==================== 内部辅助：通用重试与开机初始化 ==================== */

/**
 * @brief  通用单路传感器重试采集（首次失败且配置了总线恢复回调时自动执行恢复与重初始化）
 * @param[in]  ch  传感器通道描述符指针
 * @param[out] out 传感器统一数据包输出指针
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_channel_with_retry(const sensor_channel_t *ch, sensor_data_t *out)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (ch->read(out))
        {
            return 1U;
        }
        /* 首次失败后若支持总线恢复（如 I2C），先尝试恢复总线并重新初始化 */
        if (attempt == 0U && ch->recover != NULL)
        {
            ch->recover();
            (void)ch->init();
        }
        iwdg_feed();
    }
    return 0U;
}

/**
 * @brief  单路传感器开机初始化模板（含 OLED 状态显示、喂狗及健康掩码更新）
 * @param[in] ch 传感器通道描述符指针
 */
static void sensor_startup_channel(const sensor_channel_t *ch)
{
    uint8_t ret;

    iwdg_feed();
    oled_clear(&oled);
    oled_set_cursor(&oled, 0, 25);
    oled_printf(&oled, "*******************");
    oled_set_cursor(&oled, 0, 40);
    oled_printf(&oled, "<<<<  %s  >>>>", ch->name);
    oled_set_cursor(&oled, 0, 55);
    oled_printf(&oled, "*******************");
    oled_send_buffer(&oled);
    delay_ms(500);
    iwdg_feed();

    oled_clear(&oled);
    ret = ch->init();
    if (ret == 0U)
    {
        s_health_mask |= ch->health_bit;
        oled_set_cursor(&oled, 30, 40);
        oled_printf(&oled, "%s OK!", ch->name);
    }
    else
    {
        /* 单路初始化失败不再死循环卡死整机，标记该路异常并允许其余传感器继续工作 */
        s_health_mask &= (uint8_t)(~ch->health_bit);
        oled_set_cursor(&oled, 24, 40);
        oled_printf(&oled, "%s Err!", ch->name);
    }
    oled_send_buffer(&oled);
    delay_ms(800);
    iwdg_feed();
}

/* ==================== 对外接口实现 ==================== */

void acquisition_init(void)
{
    size_t i;

    s_health_mask = 0U;
    for (i = 0U; i < SENSOR_CHANNEL_COUNT; i++)
    {
        sensor_startup_channel(&k_sensor_channels[i]);
    }
    oled_clear(&oled);
}

uint8_t acquisition_poll(void)
{
    uint8_t mask = 0U;
    size_t i;

    s_poll_temp_valid = 0U;
    for (i = 0U; i < SENSOR_CHANNEL_COUNT; i++)
    {
        if (poll_channel_with_retry(&k_sensor_channels[i], &s_sensor_data))
        {
            mask |= k_sensor_channels[i].health_bit;
        }
    }

    s_health_mask = mask;
    s_sensor_data.health_mask = mask;

    if (mask == 0U)
    {
        s_sensor_data.data_valid = 0U;
        return ACQ_ERROR;
    }

    s_sensor_data.timestamp = get_ms();
    s_sensor_data.data_valid = 1U;
    return (mask == ACQ_SENSOR_ALL) ? ACQ_OK : ACQ_PARTIAL;
}

uint8_t acquisition_read(sensor_data_t *data)
{
    if (data == NULL)
    {
        return ACQ_ERROR;
    }

    if (!s_sensor_data.data_valid)
    {
        return ACQ_NO_DATA;
    }

    *data = s_sensor_data;
    return ACQ_OK;
}

uint8_t acquisition_get_health_mask(void)
{
    return s_health_mask;
}

uint8_t acquisition_get_healthy_count(void)
{
    uint8_t mask = s_health_mask;
    uint8_t count = 0U;

    while (mask != 0U)
    {
        count += (uint8_t)(mask & 1U);
        mask >>= 1;
    }
    return count;
}
