/**
 * @file    spi.h
 * @brief   STM32F10x 硬件 SPI 主机通用收发 BSP 接口（外设无关、带超时保护）
 */
#ifndef BSP_SPI_H
#define BSP_SPI_H

#include <stdint.h>
#include "stm32f10x.h"
#include "stm32f10x_spi.h"

/* ==================== 返回状态码 ==================== */

#define SPI_EOK      0U /**< 操作成功 */
#define SPI_ETIMEOUT 1U /**< SPI 收发或总线空闲等待超时 */
#define SPI_EINVAL   2U /**< 参数非法（外设句柄为空） */

/* ==================== 对外接口 ==================== */

/**
 * @brief  等待指定 SPI 外设总线完全空闲（BSY 位清零，供拉高片选前确保最后一位输出完成）
 * @param[in] SPIx SPI 外设句柄（SPI1 / SPI2）
 * @retval SPI_EOK      总线已空闲
 * @retval SPI_EINVAL   外设句柄为空
 * @retval SPI_ETIMEOUT 等待 BSY 清零超时
 */
uint8_t spi_wait_not_busy(SPI_TypeDef *SPIx);

/**
 * @brief  执行一次硬件 SPI 全双工单字节收发（带超时保护）
 * @param[in]  SPIx    SPI 外设句柄（SPI1 / SPI2）
 * @param[in]  tx_byte 待发送字节
 * @param[out] rx_byte 接收字节输出指针（为 NULL 时仅丢弃接收字节）
 * @retval SPI_EOK      收发成功
 * @retval SPI_EINVAL   外设句柄为空
 * @retval SPI_ETIMEOUT 等待 TXE/RXNE 标志超时
 */
uint8_t spi_transfer_byte(SPI_TypeDef *SPIx, uint8_t tx_byte, uint8_t *rx_byte);

/**
 * @brief  执行硬件 SPI 连续多字节收发（支持仅发、仅收或全双工）
 * @param[in]  SPIx   SPI 外设句柄（SPI1 / SPI2）
 * @param[in]  tx_buf 待发送数据缓冲区指针（为 NULL 时自动填充 0xFF 哑字节）
 * @param[out] rx_buf 接收数据缓冲区指针（为 NULL 时丢弃接收数据）
 * @param[in]  len    传输字节数
 * @retval SPI_EOK      传输成功
 * @retval SPI_EINVAL   外设句柄为空
 * @retval SPI_ETIMEOUT 传输过程中等待硬件标志超时
 */
uint8_t spi_transfer_buf(SPI_TypeDef *SPIx, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);

#endif /* BSP_SPI_H */
