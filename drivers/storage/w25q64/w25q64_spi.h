/**
 * @file    w25q64_spi.h
 * @brief   W25Q64 外部 Flash 硬件 SPI1 底层引脚映射与片选收发接口
 */
#ifndef DRIVERS_W25Q64_SPI_H
#define DRIVERS_W25Q64_SPI_H

#include <stdint.h>
#include "stm32f10x.h"
#include "board_config.h"
#include "spi.h"

/* ==================== 板级引脚与外设映射（来源：board_gateway.h） ==================== */

#define W25Q64_SPI_INTERFACE      BOARD_W25Q64_SPI_INTERFACE      /**< W25Q64 挂载的 SPI 外设 */
#define W25Q64_SPI_CLK_ENABLE()   BOARD_W25Q64_SPI_CLK_ENABLE()   /**< 使能 SPI 外设时钟 */

#define W25Q64_CS_GPIO_PORT       BOARD_W25Q64_CS_GPIO_PORT       /**< 片选 /CS 端口 */
#define W25Q64_CS_GPIO_PIN        BOARD_W25Q64_CS_GPIO_PIN        /**< 片选 /CS 引脚 */
#define W25Q64_SCK_GPIO_PORT      BOARD_W25Q64_SCK_GPIO_PORT      /**< 时钟 SCK 端口 */
#define W25Q64_SCK_GPIO_PIN       BOARD_W25Q64_SCK_GPIO_PIN       /**< 时钟 SCK 引脚 */
#define W25Q64_MISO_GPIO_PORT     BOARD_W25Q64_MISO_GPIO_PORT     /**< 主入从出 MISO(DO) 端口 */
#define W25Q64_MISO_GPIO_PIN      BOARD_W25Q64_MISO_GPIO_PIN      /**< 主入从出 MISO(DO) 引脚 */
#define W25Q64_MOSI_GPIO_PORT     BOARD_W25Q64_MOSI_GPIO_PORT     /**< 主出从入 MOSI(DI) 端口 */
#define W25Q64_MOSI_GPIO_PIN      BOARD_W25Q64_MOSI_GPIO_PIN      /**< 主出从入 MOSI(DI) 引脚 */
#define W25Q64_GPIO_CLK_ENABLE()  BOARD_W25Q64_GPIO_CLK_ENABLE()  /**< 使能 SPI 引脚 GPIO 时钟 */

/* ==================== SPI 总线参数 ==================== */

#define W25Q64_SPI_PRESCALER SPI_BaudRatePrescaler_128 /**< SPI1 分频系数（72 MHz / 128 = 562.5 kHz） */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 W25Q64 对应的 GPIO（CS/SCK/MISO/MOSI）及硬件 SPI1 外设（Mode 0、MSB 优先）
 * @note   先将 /CS 置高再使能 SPI 外设，满足 W25Q64FV §7.3 上电片选时序要求
 */
void w25q64_spi_init(void);

/**
 * @brief  拉低 W25Q64 片选引脚以开始一次 SPI 事务（满足 tSLCH >= 5 ns 建立时间）
 */
void w25q64_spi_start(void);

/**
 * @brief  等待 SPI1 总线空闲后拉高片选以结束当前事务（满足 tSHSL >= 50 ns 释放间隔）
 */
void w25q64_spi_stop(void);

/**
 * @brief  在片选已拉低前提下执行单字节全双工收发
 * @param[in]  tx_byte 待发送字节
 * @param[out] rx_byte 接收字节输出指针（为 NULL 时仅丢弃接收字节）
 * @retval SPI_EOK      收发成功
 * @retval SPI_ETIMEOUT 等待硬件标志超时
 */
uint8_t w25q64_spi_transfer_byte(uint8_t tx_byte, uint8_t *rx_byte);

/**
 * @brief  在片选已拉低前提下执行连续多字节收发
 * @param[in]  tx_buf 待发送数据缓冲区指针（为 NULL 时自动填充 0xFF 哑字节）
 * @param[out] rx_buf 接收数据缓冲区指针（为 NULL 时丢弃接收数据）
 * @param[in]  len    传输字节数
 * @retval SPI_EOK      传输成功
 * @retval SPI_ETIMEOUT 传输过程中等待硬件标志超时
 */
uint8_t w25q64_spi_transfer_buf(const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);

#endif /* DRIVERS_W25Q64_SPI_H */
