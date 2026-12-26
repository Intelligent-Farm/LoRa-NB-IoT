/**
 * @file    i2c.c
 * @brief   STM32F10x 硬件 I2C 主机带超时读写与总线 9 脉冲解锁 BSP 实现
 */
#include "i2c.h"
#include "app_config.h"
#include "delay.h"
#include <stddef.h>

#define I2C_SR1_BUS_ERR_MASK (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR) /**< SR1 总线异常标志掩码 */

/**
 * @brief  清除硬件 I2C 异常标志、恢复默认 NACK 位置与 ACK 使能，并发送 STOP 释放总线
 * @param[in] I2Cx I2C 外设句柄
 */
static void i2c_abort_transfer(I2C_TypeDef *I2Cx)
{
    I2C_AcknowledgeConfig(I2Cx, ENABLE);
    I2C_ClearFlag(I2Cx, I2C_FLAG_AF | I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_OVR);
    I2C_GenerateSTOP(I2Cx, ENABLE);
}

/**
 * @brief  带毫秒超时的 I2C 标志位等待
 * @param[in] I2Cx       I2C 外设句柄
 * @param[in] flag       待检测的 I2C 标志位掩码
 * @param[in] desired    期望到达的标志状态（SET / RESET）
 * @param[in] timeout_ms 超时时间（单位：毫秒）
 * @retval I2C_EOK         在超时内到达目标状态
 * @retval I2C_ERR_BUS     检测到总线错误（BERR/ARLO/OVR）
 * @retval I2C_ERR_TIMEOUT 超时未就绪
 */
static int i2c_wait_flag(I2C_TypeDef *I2Cx, uint32_t flag, FlagStatus desired, uint32_t timeout_ms)
{
    uint32_t start = get_ms();

    while (I2C_GetFlagStatus(I2Cx, flag) != desired)
    {
        if ((I2Cx->SR1 & I2C_SR1_BUS_ERR_MASK) != 0U)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_BUS;
        }
        if ((uint32_t)(get_ms() - start) >= timeout_ms)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_TIMEOUT;
        }
    }
    return I2C_EOK;
}

void i2c_bus_recover(I2C_TypeDef *I2Cx,
                     GPIO_TypeDef *scl_port, uint16_t scl_pin,
                     GPIO_TypeDef *sda_port, uint16_t sda_pin)
{
    GPIO_InitTypeDef gpio;
    uint8_t i;

    /* 1. 禁用并软件复位 I2C 外设，解除片上状态机锁死 */
    I2C_Cmd(I2Cx, DISABLE);
    I2C_SoftwareResetCmd(I2Cx, ENABLE);
    delay_us(10);
    I2C_SoftwareResetCmd(I2Cx, DISABLE);
    I2C_DeInit(I2Cx);

    /* 2. 临时将 SCL/SDA 切为普通开漏输出并拉高 */
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;

    gpio.GPIO_Pin = scl_pin;
    GPIO_Init(scl_port, &gpio);
    gpio.GPIO_Pin = sda_pin;
    GPIO_Init(sda_port, &gpio);

    GPIO_SetBits(scl_port, scl_pin);
    GPIO_SetBits(sda_port, sda_pin);
    delay_us(5);

    /* 3. 发送最多 9 个 SCL 时钟脉冲，迫使挂起的从机释放 SDA */
    for (i = 0U; i < 9U; i++)
    {
        if (GPIO_ReadInputDataBit(sda_port, sda_pin) == Bit_SET)
        {
            break;
        }
        GPIO_ResetBits(scl_port, scl_pin);
        delay_us(5);
        GPIO_SetBits(scl_port, scl_pin);
        delay_us(5);
    }

    /* 4. 手动产生完整 STOP 信号：SDA 低 -> SCL 高 -> SDA 高 */
    GPIO_ResetBits(scl_port, scl_pin);
    delay_us(5);
    GPIO_ResetBits(sda_port, sda_pin);
    delay_us(5);
    GPIO_SetBits(scl_port, scl_pin);
    delay_us(5);
    GPIO_SetBits(sda_port, sda_pin);
    delay_us(5);

    /* 5. 将 SCL/SDA 恢复为复用开漏模式，交由驱动重新 I2C_Init */
    gpio.GPIO_Mode = GPIO_Mode_AF_OD;
    gpio.GPIO_Pin = scl_pin;
    GPIO_Init(scl_port, &gpio);
    gpio.GPIO_Pin = sda_pin;
    GPIO_Init(sda_port, &gpio);
}

__weak int i2c_send_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, const uint8_t *pData, uint16_t Size)
{
    uint32_t start;
    uint16_t i;
    int ret;

    if (I2Cx == NULL || (Size > 0U && pData == NULL))
    {
        return I2C_ERR_BUS;
    }

    /* 1. 等待总线空闲 */
    ret = i2c_wait_flag(I2Cx, I2C_FLAG_BUSY, RESET, APP_I2C_TIMEOUT_MS);
    if (ret != I2C_EOK)
    {
        return ret;
    }

    /* 2. 发送起始位 */
    I2C_GenerateSTART(I2Cx, ENABLE);
    ret = i2c_wait_flag(I2Cx, I2C_FLAG_SB, SET, APP_I2C_TIMEOUT_MS);
    if (ret != I2C_EOK)
    {
        return ret;
    }

    /* 3. 寻址阶段 */
    I2C_ClearFlag(I2Cx, I2C_FLAG_AF);
    I2C_SendData(I2Cx, (uint8_t)(Addr & 0xFEU));

    start = get_ms();
    while (1)
    {
        if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_ADDR) == SET)
        {
            break;
        }
        if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_AF) == SET)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_ADDR;
        }
        if ((I2Cx->SR1 & I2C_SR1_BUS_ERR_MASK) != 0U)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_BUS;
        }
        if ((uint32_t)(get_ms() - start) >= APP_I2C_TIMEOUT_MS)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_TIMEOUT;
        }
    }

    /* 清除 ADDR */
    (void)I2C_ReadRegister(I2Cx, I2C_Register_SR1);
    (void)I2C_ReadRegister(I2Cx, I2C_Register_SR2);

    /* 4. 发送数据 */
    for (i = 0U; i < Size; i++)
    {
        start = get_ms();
        while (1)
        {
            if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_AF) == SET)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_NACK;
            }
            if ((I2Cx->SR1 & I2C_SR1_BUS_ERR_MASK) != 0U)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_BUS;
            }
            if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_TXE) == SET)
            {
                break;
            }
            if ((uint32_t)(get_ms() - start) >= APP_I2C_TIMEOUT_MS)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_TIMEOUT;
            }
        }

        I2C_SendData(I2Cx, pData[i]);
    }

    if (Size > 0U)
    {
        start = get_ms();
        while (1)
        {
            if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_AF) == SET)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_NACK;
            }
            if ((I2Cx->SR1 & I2C_SR1_BUS_ERR_MASK) != 0U)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_BUS;
            }
            if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_BTF) == SET)
            {
                break;
            }
            if ((uint32_t)(get_ms() - start) >= APP_I2C_TIMEOUT_MS)
            {
                i2c_abort_transfer(I2Cx);
                return I2C_ERR_TIMEOUT;
            }
        }
    }

    /* 5. 发送停止位 */
    I2C_GenerateSTOP(I2Cx, ENABLE);
    return I2C_EOK;
}

__weak int i2c_receive_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, uint8_t *pBuffer, uint16_t Size)
{
    uint32_t start;
    uint16_t i;
    int ret;

    if (I2Cx == NULL || (Size > 0U && pBuffer == NULL))
    {
        return I2C_ERR_BUS;
    }

    if (Size == 0U)
    {
        return I2C_EOK;
    }

    /* 确保进入传输前 ACK=1 */
    I2C_AcknowledgeConfig(I2Cx, ENABLE);

    /* 1. 等待总线空闲 */
    ret = i2c_wait_flag(I2Cx, I2C_FLAG_BUSY, RESET, APP_I2C_TIMEOUT_MS);
    if (ret != I2C_EOK)
    {
        return ret;
    }

    /* 2. 发送起始位 */
    I2C_GenerateSTART(I2Cx, ENABLE);
    ret = i2c_wait_flag(I2Cx, I2C_FLAG_SB, SET, APP_I2C_TIMEOUT_MS);
    if (ret != I2C_EOK)
    {
        return ret;
    }

    /* 3. 寻址阶段 */
    I2C_ClearFlag(I2Cx, I2C_FLAG_AF);
    I2C_SendData(I2Cx, (uint8_t)(Addr | 0x01U));

    start = get_ms();
    while (1)
    {
        if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_ADDR) == SET)
        {
            break;
        }
        if (I2C_GetFlagStatus(I2Cx, I2C_FLAG_AF) == SET)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_ADDR;
        }
        if ((I2Cx->SR1 & I2C_SR1_BUS_ERR_MASK) != 0U)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_BUS;
        }
        if ((uint32_t)(get_ms() - start) >= APP_I2C_TIMEOUT_MS)
        {
            i2c_abort_transfer(I2Cx);
            return I2C_ERR_TIMEOUT;
        }
    }

    /* 4. 数据读取（统一基于 RXNE 驱动，兼容原厂 STM32F103 与兼容芯片 r2p0，且关中断窗口 < 1 us） */
    if (Size == 1U)
    {
        /* 单字节读取：清 ADDR 前先关 ACK，极短关中断窗口内清 ADDR 并置 STOP */
        I2C_AcknowledgeConfig(I2Cx, DISABLE);
        __disable_irq();
        (void)I2C_ReadRegister(I2Cx, I2C_Register_SR1);
        (void)I2C_ReadRegister(I2Cx, I2C_Register_SR2);
        I2C_GenerateSTOP(I2Cx, ENABLE);
        __enable_irq();

        ret = i2c_wait_flag(I2Cx, I2C_FLAG_RXNE, SET, APP_I2C_TIMEOUT_MS);
        if (ret != I2C_EOK)
        {
            return ret;
        }
        pBuffer[0] = I2C_ReceiveData(I2Cx);
        I2C_AcknowledgeConfig(I2Cx, ENABLE);
    }
    else
    {
        /* 前 Size-2 个字节返回 ACK */
        I2C_AcknowledgeConfig(I2Cx, ENABLE);

        (void)I2C_ReadRegister(I2Cx, I2C_Register_SR1);
        (void)I2C_ReadRegister(I2Cx, I2C_Register_SR2);

        for (i = 0U; i < (uint16_t)(Size - 2U); i++)
        {
            ret = i2c_wait_flag(I2Cx, I2C_FLAG_RXNE, SET, APP_I2C_TIMEOUT_MS);
            if (ret != I2C_EOK)
            {
                return ret;
            }
            pBuffer[i] = I2C_ReceiveData(I2Cx);
        }

        /* 倒数第 2 字节：开中断等待 RXNE，就绪后仅在极短临界区内设 NACK + STOP 并取数 */
        ret = i2c_wait_flag(I2Cx, I2C_FLAG_RXNE, SET, APP_I2C_TIMEOUT_MS);
        if (ret != I2C_EOK)
        {
            return ret;
        }

        __disable_irq();
        I2C_AcknowledgeConfig(I2Cx, DISABLE);
        I2C_GenerateSTOP(I2Cx, ENABLE);
        pBuffer[Size - 2U] = I2C_ReceiveData(I2Cx);
        __enable_irq();

        /* 读取最后一个字节（等待 RXNE 确保移位寄存器数据已可靠送入 DR） */
        ret = i2c_wait_flag(I2Cx, I2C_FLAG_RXNE, SET, APP_I2C_TIMEOUT_MS);
        if (ret != I2C_EOK)
        {
            return ret;
        }
        pBuffer[Size - 1U] = I2C_ReceiveData(I2Cx);
        I2C_AcknowledgeConfig(I2Cx, ENABLE);
    }

    return I2C_EOK;
}
