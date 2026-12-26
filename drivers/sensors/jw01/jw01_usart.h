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

#define JW01_UART_RX_BUF_SIZE          128U /**< JW01 串口接收缓冲区字节数 */
#define JW01_FRAME_LEN                 6U   /**< JW01 协议定长数据帧长度（字节） */
#define JW01_FRAME_HEADER              0x2CU /**< JW01 固定帧头地址字节 */
#define JW01_PPM_MAX                   2000U /**< JW01 规格书标称最大量程（ppm） */

/* ==================== 错误码 ==================== */

#define JW01_EOK      0 /**< 操作成功 */
#define JW01_ERROR    1 /**< 通用错误 */
#define JW01_ETIMEOUT 2 /**< 接收或数据过期超时 */
#define JW01_EINVAL   3 /**< 参数非法 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 JW01 传感器专用串口、GPIO、断帧定时器及接收中断
 * @param[in] baudrate 串口波特率（JW01 默认 9600）
 */
void jw01_uart_init(uint32_t baudrate);

/**
 * @brief  原子重置 JW01 串口接收状态机与断帧定时器
 */
void jw01_uart_rx_restart(void);

/**
 * @brief  获取接收到的完整 JW01 原始数据帧指针
 * @return 完整帧缓冲区指针（末尾自动追加 `\0`）；尚未收满一帧时返回 NULL
 */
uint8_t *jw01_uart_rx_get_frame(void);

/**
 * @brief  获取当前完整 JW01 原始数据帧长度
 * @return 完整帧的实际字节数；尚未收满一帧时返回 0
 */
uint16_t jw01_uart_rx_get_frame_len(void);

/**
 * @brief  原子读取后台断帧中断缓存的最新有效 CO2 浓度与接收时刻
 * @param[out] ppm     CO2 浓度输出指针（单位：ppm，可为 NULL）
 * @param[out] tick_ms 该帧接收时刻输出指针（get_ms() 毫秒值，可为 NULL）
 * @retval 1 存在有效缓存并已输出
 * @retval 0 尚未收到任何有效帧
 */
uint8_t jw01_uart_get_latest_ppm(uint16_t *ppm, uint32_t *tick_ms);

#endif /* DRIVERS_JW01_USART_H */
