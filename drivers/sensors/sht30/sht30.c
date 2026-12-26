/**
 * @file    sht30.c
 * @brief   SHT30 空气温湿度传感器测量与 CRC8 校验实现
 */
#include "sht30.h"
#include <stddef.h>

static const uint16_t s_sht30_meas_cmd = SHT30_CMD_MEAS_HIGH_REP; /**< 当前测量命令（默认高重复性、无时钟拉伸） */
static const uint16_t s_sht30_meas_time = SHT30_MEAS_TIME_HIGH;   /**< 当前测量最大等待时长（ms） */

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  计算 SHT30 字节流的 CRC-8 校验值（多项式 0x31，初值 0xFF）
 * @param[in] data 待校验数据指针
 * @param[in] len  待校验字节数
 * @return 计算得到的 8 位 CRC 校验值
 */
static uint8_t sht30_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFFU;
    uint8_t byteCtr, bit;

    for (byteCtr = 0U; byteCtr < len; byteCtr++)
    {
        crc ^= data[byteCtr];
        for (bit = 8U; bit > 0U; --bit)
        {
            if ((crc & 0x80U) != 0U)
            {
                crc = (uint8_t)((crc << 1) ^ SHT30_CRC_POLYNOMIAL);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

/* ==================== 用户 API ==================== */

uint8_t sht30_init(void)
{
    /* 初始化 I2C 硬件 */
    sht30_i2c_init(SHT30_I2C_SPEED);

    /* 等待上电稳定（tPU<=1 ms）及 MCU 复位前可能未结束的高重复性测量（tMEAS_h<=15 ms）回到空闲态 */
    delay_ms(SHT30_MEAS_TIME_HIGH);

    /* 发送软复位并检查返回值 */
    return sht30_soft_reset();
}

uint8_t sht30_soft_reset(void)
{
    int ret = sht30_i2c_write_cmd(SHT30_CMD_SOFT_RESET);
    if (ret != (int)SHT30_EOK)
    {
        return (uint8_t)ret;
    }
    /* Datasheet Table 4: tSR 最大 1 ms，取 2 ms 避免 SysTick 相位截断 */
    delay_ms(SHT30_SOFT_RESET_DELAY_MS);
    return SHT30_EOK;
}

uint8_t sht30_read_humiture_raw(uint16_t *temp_raw, uint16_t *humi_raw)
{
    uint8_t buf[6];
    uint8_t crc;
    int ret;

    if (temp_raw == NULL || humi_raw == NULL)
    {
        return SHT30_EINVAL;
    }

    /* 1. 发送单次测量命令 */
    ret = sht30_i2c_write_cmd(s_sht30_meas_cmd);
    if (ret != (int)SHT30_EOK)
    {
        return (uint8_t)ret;
    }

    /* 2. 等待测量完成（覆盖最大测量时间 tMEAS_max） */
    delay_ms(s_sht30_meas_time);

    /* 3. 读取 6 字节数据（温度 2B + CRC 1B + 湿度 2B + CRC 1B） */
    ret = sht30_i2c_read_raw(buf, 6U);
    if (ret != (int)SHT30_EOK)
    {
        return (uint8_t)ret;
    }

    /* 4. 严格校验温度与湿度双路 CRC-8（同时拦截全 0x00 / 全 0xFF 粘滞总线异常） */
    crc = sht30_crc8(&buf[0], 2U);
    if (crc != buf[2])
    {
        return SHT30_ECRC;
    }
    crc = sht30_crc8(&buf[3], 2U);
    if (crc != buf[5])
    {
        return SHT30_ECRC;
    }

    /* 5. 提取 16 位大端原始值 */
    *temp_raw = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    *humi_raw = (uint16_t)(((uint16_t)buf[3] << 8) | buf[4]);

    return SHT30_EOK;
}

uint8_t sht30_measure(float *temp_celsius, float *humi_percent)
{
    uint16_t temp_raw;
    uint16_t humi_raw;
    float temp;
    float humi;
    uint8_t ret;

    if (temp_celsius == NULL || humi_percent == NULL)
    {
        return SHT30_EINVAL;
    }

    ret = sht30_read_humiture_raw(&temp_raw, &humi_raw);
    if (ret != SHT30_EOK)
    {
        return ret;
    }

    /* 温度转换公式（Datasheet 4.13）：T[°C] = -45 + 175 * (ST / (2^16 - 1)) */
    temp = -45.0f + 175.0f * ((float)temp_raw / 65535.0f);

    /* 湿度转换公式（Datasheet 4.13）：RH[%] = 100 * (SRH / (2^16 - 1)) */
    humi = 100.0f * ((float)humi_raw / 65535.0f);

    /* 物理量程有效性校验（Datasheet Table 1 & Table 2：-40~125°C，0~100%RH） */
    if (temp < SHT30_TEMP_MIN_C || temp > SHT30_TEMP_MAX_C ||
        humi < SHT30_HUMI_MIN_RH || humi > SHT30_HUMI_MAX_RH)
    {
        return SHT30_ERROR;
    }

    *temp_celsius = temp;
    *humi_percent = humi;

    return SHT30_EOK;
}
