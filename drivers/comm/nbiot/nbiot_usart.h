/**
 * @file    nbiot_usart.h
 * @brief   NB-IoT 模块（USART3 + TIM3）串口与断帧接收接口
 */
#ifndef DRIVERS_NBIOT_USART_H
#define DRIVERS_NBIOT_USART_H

#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include "stm32f10x.h"
#include "board_config.h"
#include "usart.h"
#include "delay.h"

/* ==================== 板级引脚与外设映射（来源：board_gateway.h） ==================== */

#define NBIOT_UART_TX_GPIO_PORT         BOARD_NBIOT_UART_TX_GPIO_PORT
#define NBIOT_UART_TX_GPIO_PIN          BOARD_NBIOT_UART_TX_GPIO_PIN
#define NBIOT_UART_TX_GPIO_CLK_ENABLE() BOARD_NBIOT_UART_TX_GPIO_CLK_ENABLE()

#define NBIOT_UART_RX_GPIO_PORT         BOARD_NBIOT_UART_RX_GPIO_PORT
#define NBIOT_UART_RX_GPIO_PIN          BOARD_NBIOT_UART_RX_GPIO_PIN
#define NBIOT_UART_RX_GPIO_CLK_ENABLE() BOARD_NBIOT_UART_RX_GPIO_CLK_ENABLE()

#define NBIOT_UART_INTERFACE            BOARD_NBIOT_UART_INTERFACE
#define NBIOT_UART_IRQn                 BOARD_NBIOT_UART_IRQn
#define NBIOT_UART_IRQHandler           BOARD_NBIOT_UART_IRQHandler
#define NBIOT_UART_CLK_ENABLE()         BOARD_NBIOT_UART_CLK_ENABLE()
#define NBIOT_UART_DEINIT()             BOARD_NBIOT_UART_DEINIT()

#define NBIOT_TIM_INTERFACE             BOARD_NBIOT_TIM_INTERFACE
#define NBIOT_TIM_IRQn                  BOARD_NBIOT_TIM_IRQn
#define NBIOT_TIM_IRQHandler            BOARD_NBIOT_TIM_IRQHandler
#define NBIOT_TIM_CLK_ENABLE()          BOARD_NBIOT_TIM_CLK_ENABLE()
#define NBIOT_TIM_PRESCALER             BOARD_NBIOT_TIM_PRESCALER

/* ==================== 串口收发缓冲大小 ==================== */

#define NBIOT_UART_RX_BUF_SIZE 512U
#define NBIOT_UART_TX_BUF_SIZE 512U

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 NB-IoT 串口（USART3）、GPIO、断帧定时器（TIM3）及对应中断
 * @param[in] baudrate 串口通信波特率（如 115200）
 */
void nbiot_uart_init(uint32_t baudrate);

/**
 * @brief  通过 NB-IoT 串口格式化发送数据（超出缓冲上限时自动截断）
 * @param[in] fmt printf 风格格式字符串
 * @param[in] ... 可变参数列表
 */
void nbiot_uart_printf(const char *fmt, ...);

/**
 * @brief  原子复位 NB-IoT 串口接收状态机与断帧定时器以准备接收下一帧
 */
void nbiot_uart_rx_restart(void);

/**
 * @brief  获取 NB-IoT 串口接收完成的完整数据帧指针
 * @return 完整帧缓冲区指针（末尾自动追加 `\0`）；尚未收满一帧时返回 NULL
 */
uint8_t *nbiot_uart_rx_get_frame(void);

/**
 * @brief  获取 NB-IoT 串口接收完成的完整数据帧长度
 * @return 完整帧的实际字节数；尚未收满一帧时返回 0
 */
uint16_t nbiot_uart_rx_get_frame_len(void);

/**
 * @brief  查询 NB-IoT 串口是否正处于接收半帧或等待断帧超时状态
 * @retval 1 当前已有字节进入接收缓冲但尚未达到断帧超时
 * @retval 0 接收线路空闲或已完成整帧接收
 */
uint8_t nbiot_uart_rx_is_receiving(void);

#endif /* DRIVERS_NBIOT_USART_H */
