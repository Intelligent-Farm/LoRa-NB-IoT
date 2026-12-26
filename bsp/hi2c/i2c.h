/**
 * @file    i2c.h
 * @brief   STM32F10x 硬件 I2C 主机读写与总线死锁脉冲解锁 BSP 接口
 */
#ifndef BSP_I2C_H
#define BSP_I2C_H

#include "stm32f10x.h"

/* ==================== 返回状态码 ==================== */

#define I2C_EOK         0  /**< 通信成功 */
#define I2C_ERR_ADDR    -1 /**< 从机地址无应答（NACK） */
#define I2C_ERR_NACK    -2 /**< 数据字节被从机拒收（NACK） */
#define I2C_ERR_TIMEOUT -3 /**< 等待硬件标志超时 */
#define I2C_ERR_BUS     -4 /**< 总线异常（BERR/ARLO/OVR） */

/* ==================== 对外接口 ==================== */

/**
 * @brief  通过硬件 I2C 向从机写入多个字节（全步骤带超时保护）
 * @param[in] I2Cx  I2C 外设句柄（I2C1 / I2C2）
 * @param[in] Addr  从机 8 位左对齐地址（A6..A0 0）
 * @param[in] pData 待发送数据指针
 * @param[in] Size  发送字节数
 * @retval I2C_EOK         发送成功
 * @retval I2C_ERR_ADDR    从机地址无应答
 * @retval I2C_ERR_NACK    数据字节被拒收
 * @retval I2C_ERR_TIMEOUT 等待硬件标志超时
 * @retval I2C_ERR_BUS     检测到总线异常
 */
int i2c_send_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, const uint8_t *pData, uint16_t Size);

/**
 * @brief  通过硬件 I2C 从从机读取多个字节（全步骤带超时保护）
 * @param[in]  I2Cx    I2C 外设句柄（I2C1 / I2C2）
 * @param[in]  Addr    从机 8 位左对齐地址（A6..A0 0）
 * @param[out] pBuffer 接收缓冲区指针
 * @param[in]  Size    读取字节数
 * @retval I2C_EOK         读取成功
 * @retval I2C_ERR_ADDR    从机地址无应答
 * @retval I2C_ERR_TIMEOUT 等待硬件标志超时
 * @retval I2C_ERR_BUS     检测到总线异常
 */
int i2c_receive_bytes(I2C_TypeDef *I2Cx, uint8_t Addr, uint8_t *pBuffer, uint16_t Size);

/**
 * @brief  硬件 I2C 总线死锁自恢复（软件复位外设 + 发送最多 9 个 SCL 时钟脉冲 + STOP）
 * @param[in] I2Cx     I2C 外设句柄（I2C1 / I2C2）
 * @param[in] scl_port SCL 引脚 GPIO 端口
 * @param[in] scl_pin  SCL 引脚号
 * @param[in] sda_port SDA 引脚 GPIO 端口
 * @param[in] sda_pin  SDA 引脚号
 * @note   调用后需由外设驱动重新执行 I2C_Init() 与 I2C_Cmd(ENABLE)
 */
void i2c_bus_recover(I2C_TypeDef *I2Cx,
                     GPIO_TypeDef *scl_port, uint16_t scl_pin,
                     GPIO_TypeDef *sda_port, uint16_t sda_pin);

#endif /* BSP_I2C_H */
