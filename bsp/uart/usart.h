/**
 * @file    usart.h
 * @brief   STM32F10x 串口阻塞收发与字节发送通用 BSP 接口
 */
#ifndef _USART_H_
#define _USART_H_

#include "stm32f10x.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "delay.h"

#define LINE_SEPERATOR_CR   0x00 /**< 回车分隔符 `\r` */
#define LINE_SEPERATOR_LF   0x01 /**< 换行分隔符 `\n` */
#define LINE_SEPERATOR_CRLF 0x02 /**< 回车换行分隔符 `\r\n` */

/**
 * @brief  通过串口发送单个字节
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[in] Data   待发送字节
 */
void usart_send_byte(USART_TypeDef *USARTx, const uint8_t Data);

/**
 * @brief  通过串口阻塞发送多个字节
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[in] pData  待发送数据缓冲区指针
 * @param[in] Size   待发送字节数
 */
void usart_send_bytes(USART_TypeDef *USARTx, const uint8_t *pData, uint16_t Size);

/**
 * @brief  通过串口发送单个字符
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[in] C      待发送字符
 */
void usart_send_char(USART_TypeDef *USARTx, const char C);

/**
 * @brief  通过串口发送以 NUL 结尾的字符串
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[in] Str    待发送字符串指针
 */
void usart_send_string(USART_TypeDef *USARTx, const char *Str);

/**
 * @brief  通过串口格式化打印字符串（内部缓冲区 512 字节）
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[in] Format printf 风格格式字符串
 * @param[in] ...    与 Format 对应的可变参数列表
 */
void usart_printf(USART_TypeDef *USARTx, const char *Format, ...);

/**
 * @brief  通过串口阻塞读取单个字节
 * @param[in] USARTx 串口外设句柄（如 USART1 / USART2 / USART3）
 * @return 接收到的 1 字节数据
 */
uint8_t usart_receive_byte(USART_TypeDef *USARTx);

/**
 * @brief  通过串口带超时读取多个字节
 * @param[in]  USARTx   串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[out] pDataOut 接收数据输出缓冲区
 * @param[in]  Size     期望读取的字节数
 * @param[in]  Timeout  超时时间（单位：毫秒；负数表示无限等待）
 * @return 实际读取到的字节数
 */
uint16_t usart_receive_bytes(USART_TypeDef *USARTx, uint8_t *pDataOut, uint16_t Size, int Timeout);

/**
 * @brief  通过串口带超时读取一行字符串
 * @param[in]  USARTx        串口外设句柄（如 USART1 / USART2 / USART3）
 * @param[out] pStrOut       行数据输出缓冲区（自动补充末尾 `\0`）
 * @param[in]  MaxLength     输出缓冲区最大长度（字节）
 * @param[in]  LineSeperator 行分隔符类型（LINE_SEPERATOR_CR / LINE_SEPERATOR_LF / LINE_SEPERATOR_CRLF）
 * @param[in]  Timeout       超时时间（单位：毫秒；负数表示无限等待）
 * @retval 0  成功读取到完整一行
 * @retval -1 接收超时（未在 Timeout 内收到完整行）
 * @retval -2 缓冲区长度不足或超出 MaxLength
 */
int usart_receive_line(USART_TypeDef *USARTx, char *pStrOut, uint16_t MaxLength, uint16_t LineSeperator, int Timeout);

#endif
