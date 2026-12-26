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

/**
 * @brief  初始化软件模拟 I2C 引脚（SCL/SDA 配置为开漏输出）
 */
void si2c_init(void);

/**
 * @brief  通过软件 I2C 向从机写入多个字节
 * @param[in] Addr  从机 8 位左对齐地址（A6..A0 0）
 * @param[in] pData 待发送数据缓冲区指针
 * @param[in] Size  待发送字节数
 * @retval 0  发送成功
 * @retval -1 从机寻址失败（NACK）
 * @retval -2 数据字节被拒收（NACK）
 */
int si2c_send_bytes(uint8_t Addr, const uint8_t *pData, uint16_t Size);

/**
 * @brief  通过软件 I2C 从从机读取多个字节
 * @param[in]  Addr    从机 8 位左对齐地址（A6..A0 0）
 * @param[out] pBuffer 接收缓冲区指针
 * @param[in]  Size    待读取字节数
 * @retval 0  读取成功
 * @retval -1 从机寻址失败（NACK）
 */
int si2c_receive_bytes(uint8_t Addr, uint8_t *pBuffer, uint16_t Size);

/**
 * @brief  软件 I2C 写字节兼容回调接口（供 OLED 驱动注册使用）
 * @param[in] addr  从机 8 位左对齐地址
 * @param[in] pdata 待发送数据缓冲区指针
 * @param[in] size  待发送字节数
 * @retval 0  发送成功
 * @retval -1 从机寻址失败（NACK）
 * @retval -2 数据字节被拒收（NACK）
 */
int si2c_write_bytes(uint8_t addr, const uint8_t *pdata, uint16_t size);

#endif /* BSP_SI2C_H */
