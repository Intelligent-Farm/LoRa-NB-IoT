/**
 * @file    acquisition.c
 * @brief   采集节点五路传感器初始化、单路重试与故障隔离采集实现
 */
#include "acquisition.h"
#include "app_config.h"
#include "display.h"
#include "iwdg.h"

/* 静态全局变量：缓存最新传感器数据与健康状态 */
static sensor_data_t s_sensor_data = {0};
static uint8_t s_health_mask = 0U;

/* ==================== 内部辅助：单路读取与重试封装 ==================== */

/**
 * @brief  带重试与 I2C1 自动恢复的 BH1750 光照读取
 * @param[out] lux 光照强度输出指针（单位：lux）
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_bh1750_with_retry(float *lux)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (bh1750_measure(lux) == BH1750_EOK)
        {
            return 1U;
        }
        /* 首次失败后尝试恢复 I2C1 总线并重新初始化 BH1750 */
        if (attempt == 0U)
        {
            bh1750_i2c_recover();
            (void)bh1750_init();
        }
        iwdg_feed();
    }
    return 0U;
}

/**
 * @brief  带重试与 I2C2 自动恢复的 SHT30 空气温湿度读取
 * @param[out] temp 空气温度输出指针（单位：摄氏度）
 * @param[out] humi 空气湿度输出指针（单位：%RH）
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_sht30_with_retry(float *temp, float *humi)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (sht30_measure(temp, humi) == SHT30_EOK)
        {
            return 1U;
        }
        /* 首次失败后尝试恢复 I2C2 总线并重新初始化 SHT30 */
        if (attempt == 0U)
        {
            sht30_i2c_recover();
            (void)sht30_init();
        }
        iwdg_feed();
    }
    return 0U;
}

/**
 * @brief  带重试的 SH393 土壤湿度读取
 * @param[out] percent 土壤湿度百分比输出指针（0.0 ~ 100.0 %）
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_sh393_with_retry(float *percent)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (sh393_measure(percent) == SH393_EOK)
        {
            return 1U;
        }
        iwdg_feed();
    }
    return 0U;
}

/**
 * @brief  带重试的 JW01 二氧化碳浓度读取
 * @param[out] ppm CO2 浓度输出指针（单位：ppm）
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_jw01_with_retry(uint16_t *ppm)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (jw01_measure(ppm) == JW01_EOK)
        {
            return 1U;
        }
        iwdg_feed();
    }
    return 0U;
}

/**
 * @brief  带重试的 PH4052 土壤 pH 值读取
 * @param[out] ph pH 值输出指针（0.00 ~ 14.00）
 * @retval 1 读取成功
 * @retval 0 重试耗尽仍失败
 */
static uint8_t poll_ph4052_with_retry(float *ph)
{
    uint8_t attempt;

    for (attempt = 0U; attempt <= APP_SENSOR_RETRY_COUNT; attempt++)
    {
        if (ph4052_measure(ph) == PH4052_EOK)
        {
            return 1U;
        }
        iwdg_feed();
    }
    return 0U;
}

/* ==================== 启动时带显示的容错初始化流程 ==================== */

/**
 * @brief  单路传感器开机初始化模板（含 OLED 状态显示、喂狗及健康掩码更新）
 * @param[in] name       传感器名称字符串（用于 OLED 显示）
 * @param[in] init_func  对应传感器的初始化函数指针（返回 0 表示成功）
 * @param[in] sensor_bit 该传感器对应的健康位掩码（ACQ_SENSOR_*）
 */
static void sensor_startup_common(const char *name, uint8_t (*init_func)(void), uint8_t sensor_bit)
{
    uint8_t ret;

    iwdg_feed();
    oled_clear(&oled);
    oled_set_cursor(&oled, 0, 25);
    oled_printf(&oled, "*******************");
    oled_set_cursor(&oled, 0, 40);
    oled_printf(&oled, "<<<<  %s  >>>>", name);
    oled_set_cursor(&oled, 0, 55);
    oled_printf(&oled, "*******************");
    oled_send_buffer(&oled);
    delay_ms(500);
    iwdg_feed();

    oled_clear(&oled);
    ret = init_func();
    if (ret == 0U)
    {
        s_health_mask |= sensor_bit;
        oled_set_cursor(&oled, 30, 40);
        oled_printf(&oled, "%s OK!", name);
    }
    else
    {
        /* 单路初始化失败不再死循环卡死整机，标记该路异常并允许其余传感器继续工作 */
        s_health_mask &= (uint8_t)(~sensor_bit);
        oled_set_cursor(&oled, 24, 40);
        oled_printf(&oled, "%s Err!", name);
    }
    oled_send_buffer(&oled);
    delay_ms(800);
    iwdg_feed();
}

/* ==================== 对外接口实现 ==================== */

void acquisition_init(void)
{
    s_health_mask = 0U;
    sensor_startup_common("BH1750", bh1750_init, ACQ_SENSOR_BH1750);
    sensor_startup_common("SHT30", sht30_init, ACQ_SENSOR_SHT30);
    sensor_startup_common("SH393", sh393_init, ACQ_SENSOR_SH393);
    sensor_startup_common("JW01", jw01_init, ACQ_SENSOR_JW01);
    sensor_startup_common("PH4052", ph4052_init, ACQ_SENSOR_PH4052);
    oled_clear(&oled);
}

uint8_t acquisition_poll(void)
{
    float light_val = 0.0f;
    float temp_val = 0.0f;
    float humi_val = 0.0f;
    float soil_val = 0.0f;
    float ph_val = 0.0f;
    uint16_t co2_val = 0U;
    uint8_t mask = 0U;

    if (poll_bh1750_with_retry(&light_val))
    {
        s_sensor_data.light = light_val;
        mask |= ACQ_SENSOR_BH1750;
    }

    if (poll_sht30_with_retry(&temp_val, &humi_val))
    {
        s_sensor_data.air_temp = temp_val;
        s_sensor_data.air_humi = humi_val;
        mask |= ACQ_SENSOR_SHT30;
    }

    if (poll_sh393_with_retry(&soil_val))
    {
        s_sensor_data.soil_humi = soil_val;
        mask |= ACQ_SENSOR_SH393;
    }

    if (poll_jw01_with_retry(&co2_val))
    {
        s_sensor_data.co2 = co2_val;
        mask |= ACQ_SENSOR_JW01;
    }

    if (poll_ph4052_with_retry(&ph_val))
    {
        s_sensor_data.ph = ph_val;
        mask |= ACQ_SENSOR_PH4052;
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
