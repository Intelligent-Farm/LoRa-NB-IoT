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

/* I2C 通信速率（标准模式 100kHz） */
#define SHT30_I2C_SPEED 100000

/* ==================== 从机地址配置 ==================== */

#define SHT30_ADDR_LEVEL 0 /* 0：ADDR 接低电平（0x44），1：接高电平（0x45） */

#if (SHT30_ADDR_LEVEL == 0)
#define SHT30_SLAVE_ADDR 0x88 /* 7 位地址 0x44 << 1 */
#else
#define SHT30_SLAVE_ADDR 0x8A /* 7 位地址 0x45 << 1 */
#endif

/* ==================== 错误码 ==================== */

#define SHT30_EOK   0
#define SHT30_ERROR 1

/* ==================== 对外接口 ==================== */

void sht30_i2c_init(uint32_t clock_speed);
void sht30_i2c_recover(void);
int sht30_i2c_write_cmd(uint16_t cmd);
int sht30_i2c_read_raw(uint8_t *buf, uint8_t len);

#endif /* DRIVERS_SHT30_I2C_H */
