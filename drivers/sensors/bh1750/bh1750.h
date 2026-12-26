/**
 * @file    bh1750.h
 * @brief   BH1750光照传感器驱动头文件
 * @author  Lora项目组
 * @date    2024-01-15
 * @version 1.0.0
 */

#ifndef DRIVERS_BH1750_H
#define DRIVERS_BH1750_H

#include "bh1750_i2c.h"
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "i2c.h"

/* 板级引脚映射（来源：board_node.h） */
#define BH1750_ADDR_GPIO_PORT         BOARD_BH1750_ADDR_GPIO_PORT
#define BH1750_ADDR_GPIO_PIN          BOARD_BH1750_ADDR_GPIO_PIN
#define BH1750_ADDR_GPIO_CLK_ENABLE() BOARD_BH1750_ADDR_GPIO_CLK_ENABLE()

/* IO 操作 */
#define BH1750_ADDR(x)                                                                                                                                     \
    do {                                                                                                                                                   \
        (x) ? GPIO_WriteBit(BH1750_ADDR_GPIO_PORT, BH1750_ADDR_GPIO_PIN, Bit_SET) : GPIO_WriteBit(BH1750_ADDR_GPIO_PORT, BH1750_ADDR_GPIO_PIN, Bit_RESET); \
    } while (0)

/* 命令定义（来源：BH1750FVI Datasheet P.5 Instruction Set Architecture） */
#define BH1750_CMD_POWER_DOWN  0x00U /**< 断电待机模式 */
#define BH1750_CMD_POWER_ON    0x01U /**< 上电等待测量指令 */
#define BH1750_CMD_RESET       0x07U /**< 复位内部光照数据寄存器（仅上电态有效） */
#define BH1750_CMD_CONT_H_RES  0x10U /**< 连续高分辨率模式（1 lx，典型 120 ms，最大 180 ms） */
#define BH1750_CMD_CONT_H_RES2 0x11U /**< 连续高分辨率模式 2（0.5 lx，典型 120 ms，最大 180 ms） */
#define BH1750_CMD_CONT_L_RES  0x13U /**< 连续低分辨率模式（4 lx，典型 16 ms，最大 24 ms） */
#define BH1750_CMD_ONE_H_RES   0x20U /**< 单次高分辨率模式（测完自动断电） */
#define BH1750_CMD_ONE_H_RES2  0x21U /**< 单次高分辨率模式 2（测完自动断电） */
#define BH1750_CMD_ONE_L_RES   0x23U /**< 单次低分辨率模式（测完自动断电） */

/* 测量最大等待时间（毫秒，对照 BH1750FVI Datasheet P.2 最大值留足 SysTick 1 ms 抖动裕量） */
#define BH1750_MEAS_TIME_H_RES  185U /**< 高分辨率模式最大测量时间 180 ms，留裕量取 185 ms */
#define BH1750_MEAS_TIME_H_RES2 185U /**< 高分辨率模式 2 最大测量时间 180 ms，留裕量取 185 ms */
#define BH1750_MEAS_TIME_L_RES  28U  /**< 低分辨率模式最大测量时间 24 ms，留裕量取 28 ms */

/* 默认 MTreg=69 换算灵敏度因子（Datasheet P.2 & P.11：Sensor out / Actual lx = 1.2） */
#define BH1750_SENSITIVITY_FACTOR 1.2f /**< 默认光学灵敏度换算系数（MTreg = 69） */

/**
 * @brief  BH1750 测量模式枚举
 */
typedef enum {
    BH1750_MODE_CONT_H_RES = 0, /**< 连续高分辨率模式（1 lx，最大 180 ms） */
    BH1750_MODE_CONT_H_RES2,    /**< 连续高分辨率模式 2（0.5 lx，最大 180 ms） */
    BH1750_MODE_CONT_L_RES,     /**< 连续低分辨率模式（4 lx，最大 24 ms） */
    BH1750_MODE_ONE_H_RES,      /**< 单次高分辨率模式（测完自动断电） */
    BH1750_MODE_ONE_H_RES2,     /**< 单次高分辨率模式 2（测完自动断电） */
    BH1750_MODE_ONE_L_RES       /**< 单次低分辨率模式（测完自动断电） */
} BH1750_Mode_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 BH1750 光照传感器（上电 -> 复位寄存器 -> 连续高分辨率模式并等待首帧就绪）
 * @retval BH1750_EOK      初始化成功
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_init(void);

/**
 * @brief  发送 BH1750 上电命令
 * @retval BH1750_EOK      命令发送成功
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_power_on(void);

/**
 * @brief  发送 BH1750 断电命令（进入低功耗待机模式并清除就绪状态）
 * @retval BH1750_EOK      命令发送成功
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_power_down(void);

/**
 * @brief  复位 BH1750 内部数据寄存器（若处于断电态则先发送上电命令）
 * @retval BH1750_EOK      命令发送成功
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_reset(void);

/**
 * @brief  设置 BH1750 测量模式（自动确保芯片已上电）
 * @param[in] mode 目标测量模式枚举
 * @retval BH1750_EOK      模式设置成功
 * @retval BH1750_EINVAL   无效的测量模式参数
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_set_mode(BH1750_Mode_t mode);

/**
 * @brief  读取当前光照强度值（单次模式下等待转换完成后标记芯片自动进入断电态）
 * @param[out] lux 光照强度输出指针（单位：lux）
 * @retval BH1750_EOK      读取成功
 * @retval BH1750_EINVAL   输出指针为空
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    芯片未处于测量态或 I2C 通信失败
 */
uint8_t bh1750_read_lux(float *lux);

/**
 * @brief  测量光照强度（复用连续高分辨率模式；若未就绪或异常恢复后自动重新上电并等待首帧）
 * @param[out] lux 光照强度输出指针（单位：lux）
 * @retval BH1750_EOK      测量成功
 * @retval BH1750_EINVAL   输出指针为空
 * @retval BH1750_ETIMEOUT I2C 通信超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
uint8_t bh1750_measure(float *lux);

#endif /* DRIVERS_BH1750_H */
