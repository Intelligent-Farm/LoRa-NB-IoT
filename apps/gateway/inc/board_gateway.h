/**
 * @file    board_gateway.h
 * @brief   网关端（DEVICE_GATEWAY）板级硬件引脚、外设接口与 NVIC 中断优先级总表
 * @note    修改网关端任意硬件接线或外设编号时，仅需改动本文件。
 *          特别注意：PC13 在网关端用于 NB-IoT 供电控制，严禁在网关主循环调用 led_set()。
 */
#ifndef APP_BOARD_GATEWAY_H
#define APP_BOARD_GATEWAY_H

#include "stm32f10x.h"

/* ==================== 共用人机交互（OLED / 按键 / 蜂鸣器） ==================== */

/* 0.96" OLED 软件 I2C（PB8 SCL / PB9 SDA） */
#define BOARD_SI2C_SCL_GPIO_PORT GPIOB
#define BOARD_SI2C_SCL_GPIO_PIN  GPIO_Pin_8
#define BOARD_SI2C_SCL_GPIO_CLK_ENABLE()                      \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_SI2C_SDA_GPIO_PORT GPIOB
#define BOARD_SI2C_SDA_GPIO_PIN  GPIO_Pin_9
#define BOARD_SI2C_SDA_GPIO_CLK_ENABLE()                      \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

/* 按键（PB13 KEY0 / PB14 KEY1） */
#define BOARD_KEY0_GPIO_PORT GPIOB
#define BOARD_KEY0_GPIO_PIN  GPIO_Pin_13
#define BOARD_KEY0_GPIO_CLK_ENABLE()                          \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_KEY1_GPIO_PORT GPIOB
#define BOARD_KEY1_GPIO_PIN  GPIO_Pin_14
#define BOARD_KEY1_GPIO_CLK_ENABLE()                          \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

/* 蜂鸣器（PB1） */
#define BOARD_BUZZER_GPIO_PORT GPIOB
#define BOARD_BUZZER_GPIO_PIN  GPIO_Pin_1
#define BOARD_BUZZER_GPIO_CLK_ENABLE()                        \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

/* 板载 LED 兼容定义（物理引脚 PC13 已复用给 NB-IoT PWR，网关主循环不得操作 LED） */
#define BOARD_LED_GPIO_PORT GPIOC
#define BOARD_LED_GPIO_PIN  GPIO_Pin_13
#define BOARD_LED_GPIO_CLK_ENABLE()                           \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE); \
    } while (0)

/* ==================== LoRa 模块（E22-T：USART1 + TIM1，M1=PB15，M0=GND，AUX=PA8） ==================== */

#define BOARD_LORA_AUX_GPIO_PORT GPIOA
#define BOARD_LORA_AUX_GPIO_PIN  GPIO_Pin_8
#define BOARD_LORA_AUX_GPIO_CLK_ENABLE()                      \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)

#define BOARD_LORA_MD0_GPIO_PORT GPIOB
#define BOARD_LORA_MD0_GPIO_PIN  GPIO_Pin_15
#define BOARD_LORA_MD0_GPIO_CLK_ENABLE()                      \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_LORA_UART_TX_GPIO_PORT GPIOA
#define BOARD_LORA_UART_TX_GPIO_PIN  GPIO_Pin_9
#define BOARD_LORA_UART_TX_GPIO_CLK_ENABLE()                  \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)

#define BOARD_LORA_UART_RX_GPIO_PORT GPIOA
#define BOARD_LORA_UART_RX_GPIO_PIN  GPIO_Pin_10
#define BOARD_LORA_UART_RX_GPIO_CLK_ENABLE()                  \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)

#define BOARD_LORA_UART_INTERFACE  USART1
#define BOARD_LORA_UART_IRQn       USART1_IRQn
#define BOARD_LORA_UART_IRQHandler USART1_IRQHandler
#define BOARD_LORA_UART_CLK_ENABLE()                           \
    do {                                                       \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE); \
    } while (0)
#define BOARD_LORA_UART_DEINIT()                 \
    do {                                         \
        USART_DeInit(BOARD_LORA_UART_INTERFACE); \
    } while (0)

#define BOARD_LORA_TIM_INTERFACE  TIM1
#define BOARD_LORA_TIM_IRQn       TIM1_UP_IRQn
#define BOARD_LORA_TIM_IRQHandler TIM1_UP_IRQHandler
#define BOARD_LORA_TIM_CLK_ENABLE()                          \
    do {                                                     \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE); \
    } while (0)
#define BOARD_LORA_TIM_PRESCALER 7200U

/* ==================== NB-IoT 模块（GA7：USART3 + TIM3 + PC13/PC14） ==================== */

#define BOARD_NBIOT_PWR_GPIO_PORT GPIOC
#define BOARD_NBIOT_PWR_GPIO_PIN  GPIO_Pin_13
#define BOARD_NBIOT_PWR_GPIO_CLK_ENABLE()                     \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE); \
    } while (0)

#define BOARD_NBIOT_RESET_GPIO_PORT GPIOC
#define BOARD_NBIOT_RESET_GPIO_PIN  GPIO_Pin_14
#define BOARD_NBIOT_RESET_GPIO_CLK_ENABLE()                   \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE); \
    } while (0)

#define BOARD_NBIOT_UART_TX_GPIO_PORT GPIOB
#define BOARD_NBIOT_UART_TX_GPIO_PIN  GPIO_Pin_10
#define BOARD_NBIOT_UART_TX_GPIO_CLK_ENABLE()                 \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_NBIOT_UART_RX_GPIO_PORT GPIOB
#define BOARD_NBIOT_UART_RX_GPIO_PIN  GPIO_Pin_11
#define BOARD_NBIOT_UART_RX_GPIO_CLK_ENABLE()                 \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_NBIOT_UART_INTERFACE  USART3
#define BOARD_NBIOT_UART_IRQn       USART3_IRQn
#define BOARD_NBIOT_UART_IRQHandler USART3_IRQHandler
#define BOARD_NBIOT_UART_CLK_ENABLE()                          \
    do {                                                       \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE); \
    } while (0)
#define BOARD_NBIOT_UART_DEINIT()                 \
    do {                                          \
        USART_DeInit(BOARD_NBIOT_UART_INTERFACE); \
    } while (0)

#define BOARD_NBIOT_TIM_INTERFACE  TIM3
#define BOARD_NBIOT_TIM_IRQn       TIM3_IRQn
#define BOARD_NBIOT_TIM_IRQHandler TIM3_IRQHandler
#define BOARD_NBIOT_TIM_CLK_ENABLE()                         \
    do {                                                     \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE); \
    } while (0)
#define BOARD_NBIOT_TIM_PRESCALER 7200U

/* ==================== W25Q64 外部 Flash（硬件 SPI1：PA4 CS / PA5 SCK / PA6 MISO / PA7 MOSI） ==================== */

#define BOARD_W25Q64_SPI_INTERFACE  SPI1
#define BOARD_W25Q64_SPI_CLK_ENABLE()                          \
    do {                                                       \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI1, ENABLE);   \
    } while (0)

#define BOARD_W25Q64_CS_GPIO_PORT   GPIOA
#define BOARD_W25Q64_CS_GPIO_PIN    GPIO_Pin_4
#define BOARD_W25Q64_SCK_GPIO_PORT  GPIOA
#define BOARD_W25Q64_SCK_GPIO_PIN   GPIO_Pin_5
#define BOARD_W25Q64_MISO_GPIO_PORT GPIOA
#define BOARD_W25Q64_MISO_GPIO_PIN  GPIO_Pin_6
#define BOARD_W25Q64_MOSI_GPIO_PORT GPIOA
#define BOARD_W25Q64_MOSI_GPIO_PIN  GPIO_Pin_7
#define BOARD_W25Q64_GPIO_CLK_ENABLE()                         \
    do {                                                       \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);  \
    } while (0)

/* ==================== NVIC 中断优先级规划（PriorityGroup_2：抢占 0~3，响应 0~3） ==================== */

/* LoRa USART1=0 > TIM1=1；NB-IoT USART3=1 > TIM3=2 */
#define BOARD_LORA_UART_PREEMPT_PRIO  0U
#define BOARD_LORA_UART_SUB_PRIO      0U
#define BOARD_LORA_TIM_PREEMPT_PRIO   1U
#define BOARD_LORA_TIM_SUB_PRIO       0U

#define BOARD_NBIOT_UART_PREEMPT_PRIO 1U
#define BOARD_NBIOT_UART_SUB_PRIO     0U
#define BOARD_NBIOT_TIM_PREEMPT_PRIO  2U
#define BOARD_NBIOT_TIM_SUB_PRIO      0U

#endif /* APP_BOARD_GATEWAY_H */
