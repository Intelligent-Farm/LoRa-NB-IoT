/**
 * @file    si2c.h
 * @brief   软件模拟 I2C（OLED 专用）接口头文件
 */
#ifndef BSP_SI2C_H
#define BSP_SI2C_H

#include "stm32f10x.h"
#include "board_config.h"

/* ==================== 板级引脚映射（来源：board_*.h） ==================== */

#define SI2C_SCL_GPIO_PORT         BOARD_SI2C_SCL_GPIO_PORT
#define SI2C_SCL_GPIO_PIN          BOARD_SI2C_SCL_GPIO_PIN
#define SI2C_SCL_GPIO_CLK_ENABLE() BOARD_SI2C_SCL_GPIO_CLK_ENABLE()

#define SI2C_SDA_GPIO_PORT         BOARD_SI2C_SDA_GPIO_PORT
#define SI2C_SDA_GPIO_PIN          BOARD_SI2C_SDA_GPIO_PIN
#define SI2C_SDA_GPIO_CLK_ENABLE() BOARD_SI2C_SDA_GPIO_CLK_ENABLE()

/* ==================== IO 操作 ==================== */

#define SI2C_SCL_READ() GPIO_ReadInputDataBit(SI2C_SCL_GPIO_PORT, SI2C_SCL_GPIO_PIN)
#define SI2C_SDA_READ() GPIO_ReadInputDataBit(SI2C_SDA_GPIO_PORT, SI2C_SDA_GPIO_PIN)

#define SI2C_SCL_WRITE(x)                                                                                                                      \
    do {                                                                                                                                       \
        (x) ? GPIO_WriteBit(SI2C_SCL_GPIO_PORT, SI2C_SCL_GPIO_PIN, Bit_SET) : GPIO_WriteBit(SI2C_SCL_GPIO_PORT, SI2C_SCL_GPIO_PIN, Bit_RESET); \
    } while (0)
#define SI2C_SDA_WRITE(x)                                                                                                                      \
    do {                                                                                                                                       \
        (x) ? GPIO_WriteBit(SI2C_SDA_GPIO_PORT, SI2C_SDA_GPIO_PIN, Bit_SET) : GPIO_WriteBit(SI2C_SDA_GPIO_PORT, SI2C_SDA_GPIO_PIN, Bit_RESET); \
    } while (0)

/* ==================== 对外接口 ==================== */

void si2c_init(void);
int si2c_send_bytes(uint8_t Addr, const uint8_t *pData, uint16_t Size);
int si2c_receive_bytes(uint8_t Addr, uint8_t *pBuffer, uint16_t Size);
int si2c_write_bytes(uint8_t addr, const uint8_t *pdata, uint16_t size);

#endif /* BSP_SI2C_H */
