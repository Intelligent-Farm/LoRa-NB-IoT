/**
 * @file    lora_usart.h
 * @brief   LoRa 模块（USART1 + TIM1）串口与断帧接收接口
 */
#ifndef DRIVERS_LORA_USART_H
#define DRIVERS_LORA_USART_H

#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include "board_config.h"
#include "usart.h"
#include "delay.h"
#include "sys.h"
#include "lora_types.h"

/* ==================== 板级引脚与外设映射（来源：board_*.h） ==================== */

#define LORA_UART_TX_GPIO_PORT         BOARD_LORA_UART_TX_GPIO_PORT
#define LORA_UART_TX_GPIO_PIN          BOARD_LORA_UART_TX_GPIO_PIN
#define LORA_UART_TX_GPIO_CLK_ENABLE() BOARD_LORA_UART_TX_GPIO_CLK_ENABLE()

#define LORA_UART_RX_GPIO_PORT         BOARD_LORA_UART_RX_GPIO_PORT
#define LORA_UART_RX_GPIO_PIN          BOARD_LORA_UART_RX_GPIO_PIN
#define LORA_UART_RX_GPIO_CLK_ENABLE() BOARD_LORA_UART_RX_GPIO_CLK_ENABLE()

#define LORA_UART_INTERFACE            BOARD_LORA_UART_INTERFACE
#define LORA_UART_IRQn                 BOARD_LORA_UART_IRQn
#define LORA_UART_IRQHandler           BOARD_LORA_UART_IRQHandler
#define LORA_UART_CLK_ENABLE()         BOARD_LORA_UART_CLK_ENABLE()
#define LORA_UART_DEINIT()             BOARD_LORA_UART_DEINIT()

#define LORA_TIM_INTERFACE             BOARD_LORA_TIM_INTERFACE
#define LORA_TIM_IRQn                  BOARD_LORA_TIM_IRQn
#define LORA_TIM_IRQHandler            BOARD_LORA_TIM_IRQHandler
#define LORA_TIM_CLK_ENABLE()          BOARD_LORA_TIM_CLK_ENABLE()
#define LORA_TIM_PRESCALER             BOARD_LORA_TIM_PRESCALER

/* ==================== 串口收发缓冲大小 ==================== */

#define LORA_UART_RX_BUF_SIZE 512U
#define LORA_UART_TX_BUF_SIZE 512U

/* ==================== 对外接口 ==================== */

uint8_t lora_uart_printf(const char *fmt, ...);
void lora_uart_rx_restart(void);
uint8_t *lora_uart_rx_get_frame(void);
uint16_t lora_uart_rx_get_frame_len(void);
void lora_uart_init(uint32_t baudrate);

#endif /* DRIVERS_LORA_USART_H */
