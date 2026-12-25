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

/* ==================== 从机地址配置 ==================== */

#define BH1750_ADDR_STATE 0 /* 0：ADDR 接低电平 -> 地址 0x46 */

#if (BH1750_ADDR_STATE == 0)
#define BH1750_SLAVE_ADDR 0x46 /* 7 位地址 0x23 << 1 */
#else
#define BH1750_SLAVE_ADDR 0xB8 /* 7 位地址 0x5C << 1 */
#endif

/* ==================== 错误码 ==================== */

#define BH1750_EOK      0
#define BH1750_ERROR    1
#define BH1750_ETIMEOUT 2
#define BH1750_EINVAL   3

/* ==================== 对外接口 ==================== */

void bh1750_i2c_init(uint32_t clock_speed);
void bh1750_i2c_recover(void);
int bh1750_i2c_write_cmd(uint8_t cmd);
int bh1750_i2c_read_raw(uint16_t *raw);

#endif /* DRIVERS_BH1750_I2C_H */
