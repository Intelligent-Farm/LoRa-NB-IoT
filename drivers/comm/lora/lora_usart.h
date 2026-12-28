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

/**
 * @brief  通过 LoRa 串口发送原始字节流（用于定点传输 3 字节二进制帧头 + 载荷连续发送）
 * @param[in] buf 待发送字节缓冲区
 * @param[in] len 发送字节数
 * @retval LORA_PRINTF_OK            发送成功
 * @retval LORA_PRINTF_ERR_FORMAT    参数非法（空指针或长度为 0）
 * @retval LORA_PRINTF_ERR_TRUNCATED 超过单次发送缓冲上限（已发送截断内容）
 */
uint8_t lora_uart_send_bytes(const uint8_t *buf, uint16_t len);

/**
 * @brief  通过 LoRa 串口格式化发送数据
 * @param[in] fmt printf 风格格式字符串
 * @param[in] ... 可变参数列表
 * @retval LORA_PRINTF_OK            发送成功
 * @retval LORA_PRINTF_ERR_FORMAT    格式化失败
 * @retval LORA_PRINTF_ERR_TRUNCATED 超出发送缓冲上限（已发送截断内容）
 */
uint8_t lora_uart_printf(const char *fmt, ...);

/**
 * @brief  原子复位 LoRa 串口接收状态机与断帧定时器以准备接收下一帧
 */
void lora_uart_rx_restart(void);

/**
 * @brief  获取 LoRa 串口接收完成的完整数据帧指针
 * @return 完整帧缓冲区指针（末尾自动追加 `\0`）；尚未收满一帧时返回 NULL
 */
uint8_t *lora_uart_rx_get_frame(void);

/**
 * @brief  获取 LoRa 串口接收完成的完整数据帧长度
 * @return 完整帧的实际字节数；尚未收满一帧时返回 0
 */
uint16_t lora_uart_rx_get_frame_len(void);

/**
 * @brief  初始化 LoRa 串口、GPIO、断帧定时器及对应中断
 * @param[in] baudrate 串口通信波特率（如 115200）
 */
void lora_uart_init(uint32_t baudrate);

#endif /* DRIVERS_LORA_USART_H */
