/**
 * @file    bh1750.c
 * @brief   BH1750 光照强度传感器驱动实现
 */
#include "bh1750.h"
#include <stddef.h>

static BH1750_Mode_t s_bh1750_mode = BH1750_MODE_CONT_H_RES; /**< 最近成功配置的测量模式 */
static uint8_t s_bh1750_ready = 0U;                          /**< 芯片是否处于有效测量态（断电/失败时清零） */
static uint8_t s_bh1750_wait_pending = 0U;                   /**< 切换模式或复位后是否需等待首帧积分完成 */
static uint32_t s_bh1750_meas_start_ms = 0U;                 /**< 本次测量模式启动时刻（毫秒） */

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
 * @retval BH1750_EOK      发送成功
 * @retval BH1750_ETIMEOUT 通信超时
 * @retval BH1750_ERROR    通信失败
 */
static uint8_t bh1750_send_cmd(uint8_t cmd)
{
    return (uint8_t)bh1750_i2c_write_cmd(cmd);
}

/**
 * @brief  通过底层 I2C 读取 16 位原始光照采样值
 * @param[out] raw 原始采样值输出指针
 * @retval BH1750_EOK      读取成功
 * @retval BH1750_EINVAL   参数非法
 * @retval BH1750_ETIMEOUT 通信超时
 * @retval BH1750_ERROR    通信失败
 */
static uint8_t bh1750_read_raw(uint16_t *raw)
{
    return (uint8_t)bh1750_i2c_read_raw(raw);
}

/**
 * @brief  将 16 位原始光照采样值换算为照度（lux）
 * @param[in] raw  16 位原始采样值
 * @param[in] mode 当前测量模式
 * @return 换算后的光照强度（单位：lux）
 */
static float bh1750_raw_to_lux(uint16_t raw, BH1750_Mode_t mode)
{
    float lux = (float)raw / BH1750_SENSITIVITY_FACTOR;
    if (mode == BH1750_MODE_CONT_H_RES2 || mode == BH1750_MODE_ONE_H_RES2)
    {
        lux *= 0.5f;
    }
    return lux;
}

/**
 * @brief  判断指定模式是否为单次测量模式（测完自动进入断电态）
 * @param[in] mode 测量模式枚举
 * @retval 1 单次测量模式
 * @retval 0 连续测量模式
 */
static uint8_t bh1750_is_one_time_mode(BH1750_Mode_t mode)
{
    return (mode == BH1750_MODE_ONE_H_RES ||
            mode == BH1750_MODE_ONE_H_RES2 ||
            mode == BH1750_MODE_ONE_L_RES) ? 1U : 0U;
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

    s_bh1750_ready = 0U;
    s_bh1750_wait_pending = 0U;

    /* 1. 初始化 ADDR 引脚（先拉好电平） */
    bh1750_hw_init();

    /* 2. 初始化 I2C 硬件 */
    bh1750_i2c_init(BH1750_I2C_SPEED);

    /* 3. 等待芯片上电及 DVI RC 异步复位稳定（Datasheet P.6 & P.9） */
    delay_ms(10);

    /* 4. 发送上电指令并清空数据寄存器（Reset 仅在 Power On 态有效，Datasheet P.5） */
    ret = bh1750_send_cmd(BH1750_CMD_POWER_ON);
    if (ret != BH1750_EOK)
    {
        return ret;
    }

    ret = bh1750_send_cmd(BH1750_CMD_RESET);
    if (ret != BH1750_EOK)
    {
        return ret;
    }

    /* 5. 设置为默认连续高分辨率模式，等待首帧转换就绪后才置位就绪标志 */
    ret = bh1750_send_cmd(BH1750_CMD_CONT_H_RES);
    if (ret != BH1750_EOK)
    {
        return ret;
    }
    delay_ms(BH1750_MEAS_TIME_H_RES);

    s_bh1750_mode = BH1750_MODE_CONT_H_RES;
    s_bh1750_ready = 1U;
    s_bh1750_wait_pending = 0U;
    return BH1750_EOK;
}

uint8_t bh1750_power_on(void)
{
    /* Datasheet P.4 & P.5：Power On 使芯片进入等待测量指令态，退出先前测量态 */
    s_bh1750_ready = 0U;
    s_bh1750_wait_pending = 0U;
    return bh1750_send_cmd(BH1750_CMD_POWER_ON);
}

uint8_t bh1750_power_down(void)
{
    s_bh1750_ready = 0U;
    s_bh1750_wait_pending = 0U;
    return bh1750_send_cmd(BH1750_CMD_POWER_DOWN);
}

uint8_t bh1750_reset(void)
{
    uint8_t ret;

    /* Datasheet P.5：Reset 指令在 Power Down 态无效；断电态或单次模式（可能已自动断电）先确保上电 */
    if (!s_bh1750_ready || bh1750_is_one_time_mode(s_bh1750_mode))
    {
        s_bh1750_ready = 0U;
        s_bh1750_wait_pending = 0U;
        ret = bh1750_send_cmd(BH1750_CMD_POWER_ON);
        if (ret != BH1750_EOK)
        {
            return ret;
        }
    }

    ret = bh1750_send_cmd(BH1750_CMD_RESET);
    if (ret != BH1750_EOK)
    {
        s_bh1750_ready = 0U;
        s_bh1750_wait_pending = 0U;
        return ret;
    }

    /* 连续模式下复位数据寄存器会清零结果，下次读取需等待新一轮积分完成 */
    if (s_bh1750_ready)
    {
        s_bh1750_meas_start_ms = get_ms();
        s_bh1750_wait_pending = 1U;
    }
    return BH1750_EOK;
}

uint8_t bh1750_set_mode(BH1750_Mode_t mode)
{
    uint8_t ret;
    uint8_t cmd = bh1750_mode_to_cmd(mode);

    if (cmd == 0U)
    {
        return BH1750_EINVAL;
    }

    if (!s_bh1750_ready || bh1750_is_one_time_mode(s_bh1750_mode))
    {
        s_bh1750_ready = 0U;
        s_bh1750_wait_pending = 0U;
        ret = bh1750_send_cmd(BH1750_CMD_POWER_ON);
        if (ret != BH1750_EOK)
        {
            return ret;
        }
    }

    ret = bh1750_send_cmd(cmd);
    if (ret != BH1750_EOK)
    {
        s_bh1750_ready = 0U;
        s_bh1750_wait_pending = 0U;
        return ret;
    }

    s_bh1750_mode = mode;
    s_bh1750_ready = 1U;
    s_bh1750_meas_start_ms = get_ms();
    s_bh1750_wait_pending = 1U;
    return BH1750_EOK;
}

uint8_t bh1750_read_lux(float *lux)
{
    uint16_t raw;
    uint16_t wait_ms;
    uint32_t elapsed_ms;
    uint8_t ret;
    uint8_t one_time;

    if (lux == NULL)
    {
        return BH1750_EINVAL;
    }

    if (!s_bh1750_ready)
    {
        return BH1750_ERROR;
    }

    /* 模式切换、单次启动或复位后，按已流逝时间补齐剩余积分等待（避免读到旧模式或复位零值） */
    if (s_bh1750_wait_pending)
    {
        wait_ms = bh1750_get_meas_time(s_bh1750_mode);
        elapsed_ms = (uint32_t)(get_ms() - s_bh1750_meas_start_ms);
        if (elapsed_ms < (uint32_t)wait_ms)
        {
            delay_ms((uint32_t)wait_ms - elapsed_ms);
        }
        s_bh1750_wait_pending = 0U;
    }

    one_time = bh1750_is_one_time_mode(s_bh1750_mode);
    if (one_time)
    {
        /* Datasheet P.4 & P.7：单次测量完成后芯片自动转入 Power Down 态 */
        s_bh1750_ready = 0U;
    }

    ret = bh1750_read_raw(&raw);
    if (ret != BH1750_EOK)
    {
        /* 通信异常或掉电后强制下次重新下发上电与模式指令，防止读到复位零值 */
        s_bh1750_ready = 0U;
        s_bh1750_wait_pending = 0U;
        return ret;
    }

    *lux = bh1750_raw_to_lux(raw, s_bh1750_mode);
    return BH1750_EOK;
}

uint8_t bh1750_measure(float *lux)
{
    if (lux == NULL)
    {
        return BH1750_EINVAL;
    }

    if (!s_bh1750_ready || s_bh1750_mode != BH1750_MODE_CONT_H_RES)
    {
        uint8_t ret = bh1750_set_mode(BH1750_MODE_CONT_H_RES);
        if (ret != BH1750_EOK)
        {
            return ret;
        }
    }
    return bh1750_read_lux(lux);
}
