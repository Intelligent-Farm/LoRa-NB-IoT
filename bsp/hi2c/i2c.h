/**
 * @file    i2c.h
 * @brief   STM32F10x 硬件 I2C 主机读写与总线死锁脉冲解锁 BSP 接口
 */
#ifndef BSP_I2C_H
#define BSP_I2C_H

#include "stm32f10x.h"

/* ==================== 返回状态码 ==================== */

#define I2C_EOK         0  /* 通信成功 */
#define I2C_ERR_ADDR    -1 /* 从机地址无应答（NACK） */
#define I2C_ERR_NACK    -2 /* 数据字节被从机拒收（NACK） */
#define I2C_ERR_TIMEOUT -3 /* 等待硬件标志超时 */
#define I2C_ERR_BUS     -4 /* 总线异常（BERR/ARLO/OVR） */

/* ==================== 对外接口 ==================== */

int i2c_send_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, const uint8_t *pData, uint16_t Size);
int i2c_receive_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, uint8_t *pBuffer, uint16_t Size);

/**
 * @brief   硬件 I2C 总线死锁自恢复（软件复位外设 + 发送最多 9 个 SCL 时钟脉冲 + STOP）
 * @param   I2Cx     : I2C 外设句柄（I2C1 / I2C2）
 * @param   scl_port : SCL 引脚 GPIO 端口
 * @param   scl_pin  : SCL 引脚号
 * @param   sda_port : SDA 引脚 GPIO 端口
 * @param   sda_pin  : SDA 引脚号
 * @retval  无
 * @note    调用后需由外设驱动重新执行 I2C_Init() 与 I2C_Cmd(ENABLE)。
 */
void i2c_bus_recover(I2C_TypeDef *I2Cx,
                     GPIO_TypeDef *scl_port, uint16_t scl_pin,
                     GPIO_TypeDef *sda_port, uint16_t sda_pin);

#endif /* BSP_I2C_H */
