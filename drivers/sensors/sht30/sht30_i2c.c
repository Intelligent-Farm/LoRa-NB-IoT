/**
 * @file    sht30_i2c.c
 * @brief   SHT30 硬件 I2C2 底层读写与总线自恢复实现
 */
#include "sht30_i2c.h"
#include "delay.h"
#include "i2c.h"
#include <stddef.h>

static I2C_TypeDef *s_i2c_handle = SHT30_I2C_INTERFACE;
static uint32_t s_clock_speed = SHT30_I2C_SPEED;

void sht30_i2c_init(uint32_t clock_speed)
{
    GPIO_InitTypeDef gpio;
    I2C_InitTypeDef i2c;

    if (clock_speed > 0U)
    {
        s_clock_speed = clock_speed;
    }

    SHT30_I2C_SCL_GPIO_CLK_ENABLE();
    SHT30_I2C_SDA_GPIO_CLK_ENABLE();
    SHT30_I2C_CLK_ENABLE();

    if (I2C_GetFlagStatus(s_i2c_handle, I2C_FLAG_BUSY) == SET)
    {
        i2c_bus_recover(s_i2c_handle,
                        SHT30_I2C_SCL_GPIO_PORT, SHT30_I2C_SCL_GPIO_PIN,
                        SHT30_I2C_SDA_GPIO_PORT, SHT30_I2C_SDA_GPIO_PIN);
    }

    gpio.GPIO_Pin = SHT30_I2C_SCL_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SHT30_I2C_SCL_GPIO_PORT, &gpio);

    gpio.GPIO_Pin = SHT30_I2C_SDA_GPIO_PIN;
    GPIO_Init(SHT30_I2C_SDA_GPIO_PORT, &gpio);

    I2C_StructInit(&i2c);
    i2c.I2C_Mode = I2C_Mode_I2C;
    i2c.I2C_DutyCycle = I2C_DutyCycle_2;
    i2c.I2C_OwnAddress1 = 0x00;
    i2c.I2C_Ack = I2C_Ack_Enable;
    i2c.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    i2c.I2C_ClockSpeed = s_clock_speed;
    I2C_Init(s_i2c_handle, &i2c);

    I2C_Cmd(s_i2c_handle, ENABLE);
}

void sht30_i2c_recover(void)
{
    i2c_bus_recover(s_i2c_handle,
                    SHT30_I2C_SCL_GPIO_PORT, SHT30_I2C_SCL_GPIO_PIN,
                    SHT30_I2C_SDA_GPIO_PORT, SHT30_I2C_SDA_GPIO_PIN);
    sht30_i2c_init(s_clock_speed);
}

int sht30_i2c_write_cmd(uint16_t cmd)
{
    uint8_t buf[2];
    int ret;

    buf[0] = (uint8_t)((cmd >> 8) & 0xFFU);
    buf[1] = (uint8_t)(cmd & 0xFFU);

    ret = i2c_send_bytes(s_i2c_handle, SHT30_SLAVE_ADDR, buf, 2U);
    if (ret != I2C_EOK)
    {
        if (ret == I2C_ERR_TIMEOUT || ret == I2C_ERR_BUS)
        {
            sht30_i2c_recover();
        }
        return (ret == I2C_ERR_TIMEOUT) ? (int)SHT30_ETIMEOUT : (int)SHT30_ERROR;
    }
    return (int)SHT30_EOK;
}

int sht30_i2c_read_raw(uint8_t *buf, uint8_t len)
{
    int ret;

    if (buf == NULL || len == 0U)
    {
        return (int)SHT30_EINVAL;
    }

    ret = i2c_receive_bytes(s_i2c_handle, SHT30_SLAVE_ADDR, buf, len);
    if (ret != I2C_EOK)
    {
        if (ret == I2C_ERR_TIMEOUT || ret == I2C_ERR_BUS)
        {
            sht30_i2c_recover();
        }
        return (ret == I2C_ERR_TIMEOUT) ? (int)SHT30_ETIMEOUT : (int)SHT30_ERROR;
    }
    return (int)SHT30_EOK;
}
