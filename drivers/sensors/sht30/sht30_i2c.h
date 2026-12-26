/**
 * @file    sht30_i2c.h
 * @brief   SHT30 空气温湿度传感器硬件 I2C 底层通信接口
 */
#ifndef DRIVERS_SHT30_I2C_H
#define DRIVERS_SHT30_I2C_H

#include "stm32f10x.h"
#include "board_config.h"
#include "i2c.h"

/* ==================== 板级引脚与外设映射（来源：board_node.h） ==================== */

#define SHT30_I2C_SCL_GPIO_PORT         BOARD_SHT30_I2C_SCL_GPIO_PORT
#define SHT30_I2C_SCL_GPIO_PIN          BOARD_SHT30_I2C_SCL_GPIO_PIN
#define SHT30_I2C_SCL_GPIO_CLK_ENABLE() BOARD_SHT30_I2C_SCL_GPIO_CLK_ENABLE()

#define SHT30_I2C_SDA_GPIO_PORT         BOARD_SHT30_I2C_SDA_GPIO_PORT
#define SHT30_I2C_SDA_GPIO_PIN          BOARD_SHT30_I2C_SDA_GPIO_PIN
#define SHT30_I2C_SDA_GPIO_CLK_ENABLE() BOARD_SHT30_I2C_SDA_GPIO_CLK_ENABLE()

#define SHT30_I2C_INTERFACE             BOARD_SHT30_I2C_INTERFACE
#define SHT30_I2C_CLK_ENABLE()          BOARD_SHT30_I2C_CLK_ENABLE()

/* I2C 通信速率（标准模式 100 kHz） */
#define SHT30_I2C_SPEED 100000U /**< SHT30 默认 I2C 时钟频率（Hz） */

/* ==================== 从机地址配置 ==================== */

#define SHT30_ADDR_LEVEL 0 /**< 0：ADDR 接低电平（0x44）；1：接高电平（0x45） */

#if (SHT30_ADDR_LEVEL == 0)
#define SHT30_SLAVE_ADDR 0x88U /**< 8 位左对齐从机地址（7 位 0x44 << 1） */
#else
#define SHT30_SLAVE_ADDR 0x8AU /**< 8 位左对齐从机地址（7 位 0x45 << 1） */
#endif

/* ==================== 错误码 ==================== */

#define SHT30_EOK      0U /**< 操作成功 */
#define SHT30_ERROR    1U /**< I2C 通信、设备或物理量程错误 */
#define SHT30_ETIMEOUT 2U /**< I2C 通信超时 */
#define SHT30_ECRC     3U /**< CRC-8 校验失败 */
#define SHT30_EINVAL   4U /**< 参数非法（空指针或长度为 0） */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 SHT30 使用的硬件 I2C 外设与 GPIO（上电检测到 BUSY 时自动恢复总线）
 * @param[in] clock_speed I2C 时钟频率（单位：Hz，如 100000；为 0 时沿用上次速率）
 */
void sht30_i2c_init(uint32_t clock_speed);

/**
 * @brief  强制执行 SHT30 I2C 总线死锁恢复并重新初始化外设
 */
void sht30_i2c_recover(void);

/**
 * @brief  向 SHT30 发送 16 位大端命令码（超时或总线异常时自动触发恢复）
 * @param[in] cmd 16 位命令码（如 0x2400）
 * @retval SHT30_EOK      发送成功
 * @retval SHT30_ETIMEOUT 总线等待超时
 * @retval SHT30_ERROR    I2C 通信失败
 */
int sht30_i2c_write_cmd(uint16_t cmd);

/**
 * @brief  从 SHT30 读取指定字节数原始数据（超时或总线异常时自动触发恢复）
 * @param[out] buf 接收数据缓冲区指针
 * @param[in]  len 读取字节数（通常为 6）
 * @retval SHT30_EOK      读取成功
 * @retval SHT30_EINVAL   缓冲区为空或长度为 0
 * @retval SHT30_ETIMEOUT 总线等待超时
 * @retval SHT30_ERROR    I2C 通信失败
 */
int sht30_i2c_read_raw(uint8_t *buf, uint8_t len);

#endif /* DRIVERS_SHT30_I2C_H */
