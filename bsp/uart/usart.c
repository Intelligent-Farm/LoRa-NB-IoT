/**
 * @file    usart.c
 * @brief   STM32F10x 串口阻塞收发与字节发送通用 BSP 实现
 */
#include "usart.h"

void usart_send_byte(USART_TypeDef *USARTx, const uint8_t Data)
{
    usart_send_bytes(USARTx, &Data, 1);
}

__weak void usart_send_bytes(USART_TypeDef *USARTx, const uint8_t *pData, uint16_t Size)
{
    if (Size == 0)
        return;

    for (uint16_t i = 0; i < Size; i++)
    {
        while (USART_GetFlagStatus(USARTx, USART_FLAG_TXE) == RESET)
            ; // 等待发送缓冲区空

        USART_SendData(USARTx, pData[i]); // 发送数据
    }

    while (USART_GetFlagStatus(USARTx, USART_FLAG_TC) == RESET)
        ; // 等待发送完成
}

void usart_send_char(USART_TypeDef *USARTx, const char C)
{
    usart_send_bytes(USARTx, (const uint8_t *)&C, 1);
}

void usart_send_string(USART_TypeDef *USARTx, const char *Str)
{
    usart_send_bytes(USARTx, (const uint8_t *)Str, strlen(Str));
}

void usart_printf(USART_TypeDef *USARTx, const char *Format, ...)
{
    char format_buffer[512];
    va_list argptr;

    __va_start(argptr, Format);

    vsnprintf(format_buffer, sizeof(format_buffer), Format, argptr);

    __va_end(argptr);

    usart_send_string(USARTx, format_buffer);
}

uint8_t usart_receive_byte(USART_TypeDef *USARTx)
{
    while (USART_GetFlagStatus(USARTx, USART_FLAG_RXNE) == RESET)
        ;

    return USART_ReceiveData(USARTx);
}

__weak uint16_t usart_receive_bytes(USART_TypeDef *USARTx, uint8_t *pDataOut, uint16_t Size, int Timeout)
{
    uint32_t expireTime;

    systick_init();

    if (Timeout >= 0)
    {
        expireTime = get_ms() + Timeout; // 计算过期时间，过期时间 = 当前时间+Timeout
    }

    uint16_t i = 0;

    do
    {
        if (USART_GetFlagStatus(USARTx, USART_FLAG_RXNE) == SET)
        {
            pDataOut[i++] = USART_ReceiveData(USARTx);

            if (i == Size)
                break;
        }
    } while (Timeout < 0 || get_us() < expireTime); // 判断是否超时

    return i;
}

int usart_receive_line(USART_TypeDef *USARTx, char *pStrOut, uint16_t MaxLength, uint16_t LineSeperator, int Timeout)
{
    // 如果最大长度都不足以装下行分隔符
    // 就直接返回失败
    if (MaxLength < 2 || ((LineSeperator == LINE_SEPERATOR_CRLF) && (MaxLength < 1)))
    {
        return -2;
    }

    int ret = -1;
    uint32_t expireTime;

    systick_init(); // 要用到单片机当前时间，所以初始化延迟函数

    if (Timeout >= 0)
    {
        expireTime = get_ms() + Timeout; // 计算过期时间，过期时间 = 当前时间+Timeout
    }

    uint16_t i = 0;

    do
    {
        if (USART_GetFlagStatus(USARTx, USART_FLAG_RXNE) == SET)
        {
            char c = (char)USART_ReceiveData(USARTx);
            pStrOut[i++] = c;

            if (LineSeperator == LINE_SEPERATOR_CR && c == '\r') // \r
            {
                ret = 0;
                break;
            }
            else if (LineSeperator == LINE_SEPERATOR_LF && c == '\n') // \n
            {
                ret = 0;
                break;
            }
            else if (i >= 2 && pStrOut[i - 2] == '\r' && c == '\n') // \r\n
            {
                ret = 0;
                break;
            }

            if (i == MaxLength) // 超过最大长度
            {
                ret = -2;
                break;
            }
        }
    } while (Timeout < 0 || get_ms() < expireTime); // 判断是否超时

    // 在字符串末尾增加'\0'
    if (i == MaxLength)
    {
        pStrOut[i - 1] = '\0';
    }
    else
    {
        pStrOut[i] = '\0';
    }

    return ret;
}
