/**
 * @file    bh1750.c
 * @brief   BH1750 光照强度传感器驱动实现
 */
#include "bh1750.h"

static BH1750_Mode_t g_bh1750_mode = BH1750_MODE_CONT_H_RES;

/* ==================== 硬件初始化（ADDR 引脚） ==================== */

/**
 * @brief  初始化 BH1750 ADDR 引脚为推挽输出并设置地址电平
 */
static void bh1750_hw_init(void)
{
    GPIO_InitTypeDef gpio;

    BH1750_ADDR_GPIO_CLK_ENABLE();

    gpio.GPIO_Pin = BH1750_ADDR_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(BH1750_ADDR_GPIO_PORT, &gpio);

    /* 根据 BH1750_ADDR_STATE 设置 ADDR 引脚电平（来自 bh1750_i2c.h） */
    BH1750_ADDR(BH1750_ADDR_STATE);
}

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  通过底层 I2C 发送单字节 BH1750 控制命令
 * @param[in] cmd 命令字节
 * @retval BH1750_EOK   发送成功
 * @retval BH1750_ERROR 通信失败
 */
static uint8_t bh1750_send_cmd(uint8_t cmd)
{
    return bh1750_i2c_write_cmd(cmd);
}

/**
 * @brief  通过底层 I2C 读取 16 位原始光照采样值
 * @param[out] raw 原始采样值输出指针
 * @retval BH1750_EOK   读取成功
 * @retval BH1750_ERROR 通信失败
 */
static uint8_t bh1750_read_raw(uint16_t *raw)
{
    return bh1750_i2c_read_raw(raw);
}

/**
 * @brief  将 16 位原始光照采样值换算为照度（lux）
 * @param[in] raw  16 位原始采样值
 * @param[in] mode 当前测量模式
 * @return 换算后的光照强度（单位：lux）
 */
static float bh1750_raw_to_lux(uint16_t raw, BH1750_Mode_t mode)
{
    float lux = raw / 1.2f;
    if (mode == BH1750_MODE_CONT_H_RES2 || mode == BH1750_MODE_ONE_H_RES2)
    {
        lux /= 2.0f;
    }
    return lux;
}

/**
 * @brief  获取指定测量模式所需的最大转换等待时间
 * @param[in] mode 测量模式枚举
 * @return 测量等待时长（单位：毫秒）；未知模式返回 0
 */
static uint16_t bh1750_get_meas_time(BH1750_Mode_t mode)
{
    switch (mode)
    {
    case BH1750_MODE_CONT_H_RES:
    case BH1750_MODE_CONT_H_RES2:
    case BH1750_MODE_ONE_H_RES:
    case BH1750_MODE_ONE_H_RES2:
        return BH1750_MEAS_TIME_H_RES;
    case BH1750_MODE_CONT_L_RES:
    case BH1750_MODE_ONE_L_RES:
        return BH1750_MEAS_TIME_L_RES;
    default:
        return 0;
    }
}

/**
 * @brief  将测量模式枚举映射为 BH1750 硬件命令字节
 * @param[in] mode 测量模式枚举
 * @return 对应的命令字节；无效模式返回 0
 */
static uint8_t bh1750_mode_to_cmd(BH1750_Mode_t mode)
{
    switch (mode)
    {
    case BH1750_MODE_CONT_H_RES:
        return BH1750_CMD_CONT_H_RES;
    case BH1750_MODE_CONT_H_RES2:
        return BH1750_CMD_CONT_H_RES2;
    case BH1750_MODE_CONT_L_RES:
        return BH1750_CMD_CONT_L_RES;
    case BH1750_MODE_ONE_H_RES:
        return BH1750_CMD_ONE_H_RES;
    case BH1750_MODE_ONE_H_RES2:
        return BH1750_CMD_ONE_H_RES2;
    case BH1750_MODE_ONE_L_RES:
        return BH1750_CMD_ONE_L_RES;
    default:
        return 0;
    }
}

/* ==================== 用户 API ==================== */

uint8_t bh1750_init(void)
{
    uint8_t ret;

    /* 1. 初始化 ADDR 引脚（先拉好电平） */
    bh1750_hw_init();

    /* 2. 初始化 I2C 硬件 */
    bh1750_i2c_init(100000);

    /* 3. 等待芯片上电稳定 */
    delay_ms(10);

    /* 4. 发送上电指令 */
    ret = bh1750_send_cmd(BH1750_CMD_POWER_ON);
    if (ret != BH1750_EOK)
    {
        return ret;
    }

    /* 5. 设置为默认连续高分辨率模式，并仅在初始化时等待一次首帧就绪 */
    g_bh1750_mode = BH1750_MODE_CONT_H_RES;
    ret = bh1750_send_cmd(BH1750_CMD_CONT_H_RES);
    if (ret != BH1750_EOK)
    {
        return ret;
    }
    delay_ms(BH1750_MEAS_TIME_H_RES);
    return BH1750_EOK;
}

uint8_t bh1750_power_on(void)
{
    return bh1750_send_cmd(BH1750_CMD_POWER_ON);
}

uint8_t bh1750_power_down(void)
{
    return bh1750_send_cmd(BH1750_CMD_POWER_DOWN);
}

uint8_t bh1750_reset(void)
{
    return bh1750_send_cmd(BH1750_CMD_RESET);
}

uint8_t bh1750_set_mode(BH1750_Mode_t mode)
{
    uint8_t cmd = bh1750_mode_to_cmd(mode);
    if (cmd == 0)
    {
        return BH1750_EINVAL;
    }

    if (bh1750_send_cmd(cmd) != BH1750_EOK)
    {
        return BH1750_ERROR;
    }

    g_bh1750_mode = mode;
    return BH1750_EOK;
}

uint8_t bh1750_read_lux(float *lux)
{
    uint16_t raw;
    uint16_t wait_ms;

    if (g_bh1750_mode == BH1750_MODE_ONE_H_RES ||
        g_bh1750_mode == BH1750_MODE_ONE_H_RES2 ||
        g_bh1750_mode == BH1750_MODE_ONE_L_RES)
    {
        wait_ms = bh1750_get_meas_time(g_bh1750_mode);
        if (wait_ms > 0)
        {
            delay_ms(wait_ms);
        }
    }

    if (bh1750_read_raw(&raw) != BH1750_EOK)
    {
        return BH1750_ERROR;
    }

    *lux = bh1750_raw_to_lux(raw, g_bh1750_mode);
    return BH1750_EOK;
}

uint8_t bh1750_measure(float *lux)
{
    if (g_bh1750_mode != BH1750_MODE_CONT_H_RES)
    {
        uint8_t ret = bh1750_set_mode(BH1750_MODE_CONT_H_RES);
        if (ret != BH1750_EOK)
        {
            return ret;
        }
        delay_ms(BH1750_MEAS_TIME_H_RES);
    }
    return bh1750_read_lux(lux);
}
