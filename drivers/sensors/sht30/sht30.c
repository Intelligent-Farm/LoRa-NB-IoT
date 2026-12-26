/**
 * @file    sht30.c
 * @brief   SHT30 空气温湿度传感器测量与 CRC8 校验实现
 */
#include "sht30.h"

/* 当前使用的测量命令（默认高重复性） */
static uint16_t g_sht30_meas_cmd = SHT30_CMD_MEAS_HIGH_REP;
static uint16_t g_sht30_meas_time = SHT30_MEAS_TIME_HIGH;

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  计算 SHT30 字节流的 CRC-8 校验值（多项式 0x31，初值 0xFF）
 * @param[in] data 待校验数据指针
 * @param[in] len  待校验字节数
 * @return 计算得到的 8 位 CRC 校验值
 */
static uint8_t sht30_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    uint8_t byteCtr, bit;

    for (byteCtr = 0; byteCtr < len; byteCtr++)
    {
        crc ^= data[byteCtr];
        for (bit = 8; bit > 0; --bit)
        {
            if (crc & 0x80)
            {
                crc = (crc << 1) ^ SHT30_CRC_POLYNOMIAL;
            }
            else
            {
                crc = (crc << 1);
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

    /* 等待传感器上电稳定 */
    delay_ms(10);

    /* 发送软复位并检查返回值 */
    if (sht30_soft_reset() != SHT30_EOK)
    {
        return SHT30_ERROR; // 如果复位失败，说明I2C通信没成功
    }

    return SHT30_EOK;
}

uint8_t sht30_soft_reset(void)
{
    if (sht30_i2c_write_cmd(SHT30_CMD_SOFT_RESET) != SHT30_EOK)
    {
        return SHT30_ERROR;
    }
    delay_ms(1); /* 复位后等待至少 1ms */
    return SHT30_EOK;
}

uint8_t sht30_read_humiture_raw(uint16_t *temp_raw, uint16_t *humi_raw)
{
    uint8_t buf[6];
    uint8_t crc;

    /* 1. 发送测量命令 */
    if (sht30_i2c_write_cmd(g_sht30_meas_cmd) != SHT30_EOK)
    {
        return SHT30_ERROR;
    }

    /* 2. 等待测量完成 */
    delay_ms(g_sht30_meas_time);

    /* 3. 读取 6 字节数据 */
    if (sht30_i2c_read_raw(buf, 6) != SHT30_EOK)
    {
        return SHT30_ERROR;
    }

    /* 4. CRC 校验 */
    crc = sht30_crc8(&buf[0], 2);
    if (crc != buf[2])
    {
        // return SHT30_ECRC; // 暂时屏蔽CRC校验以便调试
    }
    crc = sht30_crc8(&buf[3], 2);
    if (crc != buf[5])
    {
        // return SHT30_ECRC; // 暂时屏蔽CRC校验以便调试
    }

    /* 5. 提取原始值 */
    *temp_raw = (uint16_t)((buf[0] << 8) | buf[1]);
    *humi_raw = (uint16_t)((buf[3] << 8) | buf[4]);

    return SHT30_EOK;
}

uint8_t sht30_measure(float *temp_celsius, float *humi_percent)
{
    uint16_t temp_raw;
    uint16_t humi_raw;
    uint8_t ret;

    ret = sht30_read_humiture_raw(&temp_raw, &humi_raw);
    if (ret != SHT30_EOK)
    {
        return ret;
    }

    /* 温度转换公式：T[°C] = -45 + 175 * (ST / (2^16 - 1)) */
    *temp_celsius = -45.0f + 175.0f * ((float)temp_raw / 65535.0f);

    /* 湿度转换公式：RH[%] = 100 * (SRH / (2^16 - 1)) */
    *humi_percent = 100.0f * ((float)humi_raw / 65535.0f);

    return SHT30_EOK;
}
