/**
 * @file    bh1750_i2c.c
 * @brief   BH1750 硬件 I2C1 底层读写与总线自恢复实现
 */
#include "bh1750_i2c.h"

static I2C_TypeDef *s_i2c_handle = BH1750_I2C_INTERFACE;
static uint32_t s_clock_speed = 100000U;

/**
 * @brief   初始化 BH1750 使用的 I2C1 硬件（若上电检测到 BUSY 自动先执行总线恢复）
 * @param   clock_speed : I2C 时钟速率（如 100000）
 * @retval  无
 */
void bh1750_i2c_init(uint32_t clock_speed)
{
    GPIO_InitTypeDef gpio;
    I2C_InitTypeDef i2c;

    if (clock_speed > 0U)
    {
        s_clock_speed = clock_speed;
    }

    BH1750_I2C_SCL_GPIO_CLK_ENABLE();
    BH1750_I2C_SDA_GPIO_CLK_ENABLE();
    BH1750_I2C_CLK_ENABLE();

    if (I2C_GetFlagStatus(s_i2c_handle, I2C_FLAG_BUSY) == SET)
    {
        i2c_bus_recover(s_i2c_handle,
                        BH1750_I2C_SCL_GPIO_PORT, BH1750_I2C_SCL_GPIO_PIN,
                        BH1750_I2C_SDA_GPIO_PORT, BH1750_I2C_SDA_GPIO_PIN);
    }

    gpio.GPIO_Pin = BH1750_I2C_SCL_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BH1750_I2C_SCL_GPIO_PORT, &gpio);

    gpio.GPIO_Pin = BH1750_I2C_SDA_GPIO_PIN;
    GPIO_Init(BH1750_I2C_SDA_GPIO_PORT, &gpio);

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

/**
 * @brief   强制恢复 BH1750 I2C1 总线并重新初始化外设
 * @param   无
 * @retval  无
 */
void bh1750_i2c_recover(void)
{
    i2c_bus_recover(s_i2c_handle,
                    BH1750_I2C_SCL_GPIO_PORT, BH1750_I2C_SCL_GPIO_PIN,
                    BH1750_I2C_SDA_GPIO_PORT, BH1750_I2C_SDA_GPIO_PIN);
    bh1750_i2c_init(s_clock_speed);
}

/**
 * @brief   通过 I2C 发送单字节命令（超时/总线异常自动触发总线恢复）
 * @param   cmd : 命令字节
 * @retval  BH1750_EOK : 成功，BH1750_ERROR : 失败
 */
int bh1750_i2c_write_cmd(uint8_t cmd)
{
    int ret = i2c_send_bytes(s_i2c_handle, BH1750_SLAVE_ADDR, &cmd, 1U);
    if (ret != I2C_EOK)
    {
        if (ret == I2C_ERR_TIMEOUT || ret == I2C_ERR_BUS)
        {
            bh1750_i2c_recover();
        }
        return BH1750_ERROR;
    }
    return BH1750_EOK;
}

/**
 * @brief   通过 I2C 读取 2 字节原始光照数据（超时/总线异常自动触发总线恢复）
 * @param   raw : 输出 16 位原始值
 * @retval  BH1750_EOK : 成功，BH1750_ERROR : 失败
 */
int bh1750_i2c_read_raw(uint16_t *raw)
{
    uint8_t buf[2];
    int ret = i2c_receive_bytes(s_i2c_handle, BH1750_SLAVE_ADDR, buf, 2U);
    if (ret != I2C_EOK)
    {
        if (ret == I2C_ERR_TIMEOUT || ret == I2C_ERR_BUS)
        {
            bh1750_i2c_recover();
        }
        return BH1750_ERROR;
    }
    *raw = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    return BH1750_EOK;
}
