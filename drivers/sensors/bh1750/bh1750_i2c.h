/**
 * @file    bh1750_i2c.h
 * @brief   BH1750 光照传感器硬件 I2C 底层通信接口
 */
#ifndef DRIVERS_BH1750_I2C_H
#define DRIVERS_BH1750_I2C_H

#include "stm32f10x.h"
#include "board_config.h"
#include "i2c.h"

/* ==================== 板级引脚与外设映射（来源：board_node.h） ==================== */

#define BH1750_I2C_SCL_GPIO_PORT         BOARD_BH1750_I2C_SCL_GPIO_PORT
#define BH1750_I2C_SCL_GPIO_PIN          BOARD_BH1750_I2C_SCL_GPIO_PIN
#define BH1750_I2C_SCL_GPIO_CLK_ENABLE() BOARD_BH1750_I2C_SCL_GPIO_CLK_ENABLE()

#define BH1750_I2C_SDA_GPIO_PORT         BOARD_BH1750_I2C_SDA_GPIO_PORT
#define BH1750_I2C_SDA_GPIO_PIN          BOARD_BH1750_I2C_SDA_GPIO_PIN
#define BH1750_I2C_SDA_GPIO_CLK_ENABLE() BOARD_BH1750_I2C_SDA_GPIO_CLK_ENABLE()

#define BH1750_I2C_INTERFACE             BOARD_BH1750_I2C_INTERFACE
#define BH1750_I2C_CLK_ENABLE()          BOARD_BH1750_I2C_CLK_ENABLE()

/* I2C 通信速率（标准模式 100 kHz，芯片支持最高 400 kHz） */
#define BH1750_I2C_SPEED  100000U /**< BH1750 默认 I2C 时钟频率（Hz） */

/* ==================== 从机地址配置 ==================== */

#define BH1750_ADDR_STATE 0 /**< 0：ADDR 接低电平（0x23）；1：接高电平（0x5C） */

#if (BH1750_ADDR_STATE == 0)
#define BH1750_SLAVE_ADDR 0x46U /**< 8 位左对齐从机地址（7 位 0x23 << 1） */
#else
#define BH1750_SLAVE_ADDR 0xB8U /**< 8 位左对齐从机地址（7 位 0x5C << 1） */
#endif

/* ==================== 错误码 ==================== */

#define BH1750_EOK      0U /**< 操作成功 */
#define BH1750_ERROR    1U /**< I2C 通信或设备错误 */
#define BH1750_ETIMEOUT 2U /**< 通信超时 */
#define BH1750_EINVAL   3U /**< 参数非法 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 BH1750 使用的硬件 I2C 外设与 GPIO（上电检测到 BUSY 时自动恢复总线）
 * @param[in] clock_speed I2C 时钟频率（单位：Hz，如 100000；为 0 时沿用上次速率）
 */
void bh1750_i2c_init(uint32_t clock_speed);

/**
 * @brief  强制执行 BH1750 I2C 总线死锁恢复并重新初始化外设
 */
void bh1750_i2c_recover(void);

/**
 * @brief  通过硬件 I2C 向 BH1750 发送单字节命令（超时或总线异常时自动触发恢复）
 * @param[in] cmd 命令字节
 * @retval BH1750_EOK      发送成功
 * @retval BH1750_ETIMEOUT 总线等待超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
int bh1750_i2c_write_cmd(uint8_t cmd);

/**
 * @brief  通过硬件 I2C 读取 BH1750 的 2 字节大端原始光照数据（超时或总线异常时自动触发恢复）
 * @param[out] raw 16 位原始光照值输出指针
 * @retval BH1750_EOK      读取成功
 * @retval BH1750_EINVAL   输出指针为空
 * @retval BH1750_ETIMEOUT 总线等待超时
 * @retval BH1750_ERROR    I2C 通信失败
 */
int bh1750_i2c_read_raw(uint16_t *raw);

#endif /* DRIVERS_BH1750_I2C_H */
