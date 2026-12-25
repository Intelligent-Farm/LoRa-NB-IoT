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

void nbiot_uart_init(uint32_t baudrate);
void nbiot_uart_printf(const char *fmt, ...);
void nbiot_uart_rx_restart(void);
uint8_t *nbiot_uart_rx_get_frame(void);
uint16_t nbiot_uart_rx_get_frame_len(void);

#endif /* DRIVERS_NBIOT_USART_H */
