#ifndef __LORA_UART_H
#define __LORA_UART_H

#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include "usart.h"          /* 标准库串口驱动 */
#include "delay.h"          /* 延时函数（用于获取 tick） */
#include "sys.h"
#include "lora_types.h"

/* 引脚定义 */
#define LORA_UART_TX_GPIO_PORT           GPIOA
#define LORA_UART_TX_GPIO_PIN            GPIO_Pin_9
#define LORA_UART_TX_GPIO_CLK_ENABLE()   do{ RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); }while(0)

#define LORA_UART_RX_GPIO_PORT           GPIOA
#define LORA_UART_RX_GPIO_PIN            GPIO_Pin_10
#define LORA_UART_RX_GPIO_CLK_ENABLE()   do{ RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); }while(0)

#define LORA_UART_INTERFACE              USART1
#define LORA_UART_IRQn                   USART1_IRQn
#define LORA_UART_IRQHandler             USART1_IRQHandler
#define LORA_UART_CLK_ENABLE()           do{ RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE); }while(0)
#define LORA_UART_DEINIT()              do{ USART_DeInit(LORA_UART_INTERFACE); }while(0)   /* 复位 USART3 至默认状态 */


#define LORA_TIM_INTERFACE               TIM1
#define LORA_TIM_IRQn                    TIM1_UP_IRQn
#define LORA_TIM_IRQHandler              TIM1_UP_IRQHandler
#define LORA_TIM_CLK_ENABLE()            do{ RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE); }while(0)
#define LORA_TIM_PRESCALER               7200   /* 可根据时钟频率重新计算 */

/* UART收发缓冲大小 */
#define LORA_UART_RX_BUF_SIZE            512
#define LORA_UART_TX_BUF_SIZE            512

/* 操作函数 */
uint8_t lora_uart_printf(const char *fmt, ...); /* LoRa UART printf */
void lora_uart_rx_restart(void);                /* LoRa UART重新开始接收数据 */
uint8_t *lora_uart_rx_get_frame(void);          /* 获取lora UART接收到的一帧数据 */
uint16_t lora_uart_rx_get_frame_len(void);      /* 获取lora UART接收到的一帧数据的长度 */
void lora_uart_init(uint32_t baudrate);         /* LoRa UART初始化 */

#endif
