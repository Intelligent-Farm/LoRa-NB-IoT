/**
 * @file    si2c.c
 * @brief   软件模拟 I2C（OLED 专用）底层时序实现
 */
#include "si2c.h"

static uint8_t si2c_send_byte(uint8_t Byte);
static uint8_t si2c_receive_byte(uint8_t Ack);
static void si2c_send_stop(void);

/**
 * @brief  软件 I2C 时序粗略微秒延时
 * @param[in] us 延时微秒数（空循环计数近似）
 */
static void delay(uint32_t us)
{
    for (volatile uint32_t i = 0; i < 8 * us; i++)
        ;
}

/**
 * @brief  配置软件 I2C 对应的 SCL/SDA GPIO 为开漏输出并拉高
 */
static void si2c_hw_init(void)
{
    GPIO_InitTypeDef gpio;

    // #1. 先使能 SCL 与 SDA 所在 GPIO 端口时钟，再预置输出高电平
    SI2C_SCL_GPIO_CLK_ENABLE();
    SI2C_SDA_GPIO_CLK_ENABLE();

    // #2. 对 SCL 和 SDA 写 1（释放总线）
    SI2C_SCL_WRITE(1);
    SI2C_SDA_WRITE(1);

    // #3. 初始化SCL引脚为输出开漏
    gpio.GPIO_Pin = SI2C_SCL_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(SI2C_SCL_GPIO_PORT, &gpio);

    // #4. 初始化SDA引脚为输出开漏
    gpio.GPIO_Pin = SI2C_SDA_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(SI2C_SDA_GPIO_PORT, &gpio);
}

void si2c_init(void)
{
    si2c_hw_init();
}

/**
 * @brief  通过软件 I2C 发送单个字节并采样从机应答位
 * @param[in] Byte 待发送字节
 * @retval 0 从机返回 ACK
 * @retval 1 从机返回 NACK
 */
static uint8_t si2c_send_byte(uint8_t Byte)
{
    for (int8_t i = 7; i >= 0; i--)
    {
        SI2C_SCL_WRITE(0);                            // 将SCL拉低
        SI2C_SDA_WRITE((Byte & (0x01 << i)) ? 1 : 0); // 变SDA的电压
        delay(2);                                     // 延迟1/2周期

        SI2C_SCL_WRITE(1); // 将SCL拉高
        delay(2);          // 延迟1/2周期
    }

    // 读取ACK
    SI2C_SCL_WRITE(0); // 将SCL拉低
    SI2C_SDA_WRITE(1); // 将SDA释放
    delay(2);          // 延迟1/4周期

    SI2C_SCL_WRITE(1); // 将SCL拉高
    delay(2);          // 延迟1/4周期

    // 返回ACK状态（0表示ACK，1表示NAK）
    return SI2C_SDA_READ();
}

__weak int si2c_send_bytes(uint8_t Addr, const uint8_t *pData, uint16_t Size)
{
    SI2C_SDA_WRITE(1);
    SI2C_SCL_WRITE(1);

    // #1. 发送起始位
    SI2C_SDA_WRITE(0);
    delay(1);

    // #2. 发送从机地址+RW
    if (si2c_send_byte(Addr & 0xfe) != 0)
    {
        si2c_send_stop();
        return -1; // 寻址失败
    }

    // #3. 发送数据
    for (uint16_t i = 0; i < Size; i++)
    {
        if (si2c_send_byte(pData[i]) != 0)
        {
            si2c_send_stop();
            return -2; // 数据被拒收
        }
    }

    // #4. 发送停止位
    si2c_send_stop();

    return 0;
}

/**
 * @brief  通过软件 I2C 从从机读取单个字节并发送应答位
 * @param[in] Ack 应答控制（0：回复 NACK，非 0：回复 ACK）
 * @return 读取到的 1 字节数据
 */
static uint8_t si2c_receive_byte(uint8_t Ack)
{
    uint8_t ret = 0;

    for (int8_t i = 7; i >= 0; i--)
    {
        SI2C_SCL_WRITE(0); // scl拉低
        SI2C_SDA_WRITE(1); // 释放SDA
        delay(2);          // 延迟1/2周期
        SI2C_SCL_WRITE(1); // scl拉高
        delay(2);          // 延迟1/2周期

        if (SI2C_SDA_READ() == Bit_SET) // 如果读到的比特位为1
        {
            ret |= 0x01 << i; // 写入比特位
        }
        else // 如果读到的比特位为0
        {
            // 什么也不干
        }
    }

    // 回复ACK或NAK

    SI2C_SCL_WRITE(0); // scl拉低

    if (Ack)
    {
        SI2C_SDA_WRITE(0); // sda拉低
    }
    else
    {
        SI2C_SDA_WRITE(1); // sda拉高
    }

    delay(2); // 延迟1/2周期
    SI2C_SCL_WRITE(1); // 第 9 个时钟脉冲高电平，让从机采样 ACK/NAK
    delay(2);
    SI2C_SCL_WRITE(0);

    return ret;
}

__weak int si2c_receive_bytes(uint8_t Addr, uint8_t *pBuffer, uint16_t Size)
{
    SI2C_SDA_WRITE(1);
    SI2C_SCL_WRITE(1);

    // #1. 发送起始位
    SI2C_SDA_WRITE(0);
    delay(1);

    // #2. 发送从机地址+RW
    if (si2c_send_byte(Addr | 0x01) != 0)
    {
        si2c_send_stop();
        return -1; // 寻址失败
    }

    // #3. 接收
    for (uint16_t i = 0; i < Size; i++)
    {
        // 最后字节回NAK(0)，其他回ACK(1)
        pBuffer[i] = si2c_receive_byte((i == Size - 1) ? 0 : 1);
    }

    // #4. 发送停止位
    si2c_send_stop();

    return 0;
}

int si2c_write_bytes(uint8_t addr, const uint8_t *pdata, uint16_t size)
{
    return si2c_send_bytes(addr, pdata, size);
}

/**
 * @brief  在软件 I2C 总线上产生 STOP 停止信号
 */
static void si2c_send_stop(void)
{
    SI2C_SCL_WRITE(0); // scl拉低
    delay(1);          // 延迟1/4周期
    SI2C_SDA_WRITE(0); // sda拉低
    delay(1);          // 延迟1/4周期
    SI2C_SCL_WRITE(1); // scl拉高
    delay(1);          // 延迟1/4周期
    SI2C_SDA_WRITE(1); // sda拉高
    delay(1);          // 延迟1/4周期
}
