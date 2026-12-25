/**
 * @file    jw01_usart.h
 * @brief   JW01 二氧化碳传感器（USART2 + TIM2）串口与断帧接收接口
 */
#ifndef DRIVERS_JW01_USART_H
#define DRIVERS_JW01_USART_H

#include <stddef.h>
#include "stm32f10x.h"
#include "board_config.h"
#include "usart.h"
#include "delay.h"

/* ==================== 板级引脚与外设映射（来源：board_node.h） ==================== */

#define JW01_UART_TX_GPIO_PORT         BOARD_JW01_UART_TX_GPIO_PORT
#define JW01_UART_TX_GPIO_PIN          BOARD_JW01_UART_TX_GPIO_PIN
#define JW01_UART_TX_GPIO_CLK_ENABLE() BOARD_JW01_UART_TX_GPIO_CLK_ENABLE()

#define JW01_UART_RX_GPIO_PORT         BOARD_JW01_UART_RX_GPIO_PORT
#define JW01_UART_RX_GPIO_PIN          BOARD_JW01_UART_RX_GPIO_PIN
#define JW01_UART_RX_GPIO_CLK_ENABLE() BOARD_JW01_UART_RX_GPIO_CLK_ENABLE()

#define JW01_UART_INTERFACE            BOARD_JW01_UART_INTERFACE
#define JW01_UART_IRQn                 BOARD_JW01_UART_IRQn
#define JW01_UART_IRQHandler           BOARD_JW01_UART_IRQHandler
#define JW01_UART_CLK_ENABLE()         BOARD_JW01_UART_CLK_ENABLE()
#define JW01_UART_DEINIT()             BOARD_JW01_UART_DEINIT()

#define JW01_TIM_INTERFACE             BOARD_JW01_TIM_INTERFACE
#define JW01_TIM_IRQn                  BOARD_JW01_TIM_IRQn
#define JW01_TIM_IRQHandler            BOARD_JW01_TIM_IRQHandler
#define JW01_TIM_CLK_ENABLE()          BOARD_JW01_TIM_CLK_ENABLE()
#define JW01_TIM_PRESCALER             BOARD_JW01_TIM_PRESCALER

#define JW01_UART_RX_BUF_SIZE          128U

/* ==================== 错误码 ==================== */

#define JW01_EOK      0
#define JW01_ERROR    1
#define JW01_ETIMEOUT 2
#define JW01_EINVAL   3

/* ==================== 对外接口 ==================== */

void jw01_uart_init(uint32_t baudrate);
void jw01_uart_rx_restart(void);
uint8_t *jw01_uart_rx_get_frame(void);
uint16_t jw01_uart_rx_get_frame_len(void);
uint8_t jw01_uart_get_latest_ppm(uint16_t *ppm, uint32_t *tick_ms);

#endif /* DRIVERS_JW01_USART_H */
