/**
 * @file    board_actuator.h
 * @brief   执行器节点（DEVICE_ACTUATOR）板级硬件引脚、外设接口与 NVIC 中断优先级总表
 * @note    修改执行端任意硬件接线或外设编号时，仅需改动本文件。
 */
#ifndef APP_BOARD_ACTUATOR_H
#define APP_BOARD_ACTUATOR_H

#include "stm32f10x.h"

/* ==================== 共用人机交互（OLED / 按键 / 蜂鸣器 / LED） ==================== */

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

/* 板载 LED（PC13，状态指示） */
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

/* ==================== 旋转编码器（EC11：TIM4 硬件正交解码，A=PB6 / B=PB7） ==================== */

#define BOARD_ENCODER_A_GPIO_PORT   GPIOB
#define BOARD_ENCODER_A_GPIO_PIN    GPIO_Pin_6
#define BOARD_ENCODER_B_GPIO_PORT   GPIOB
#define BOARD_ENCODER_B_GPIO_PIN    GPIO_Pin_7
#define BOARD_ENCODER_GPIO_CLK_ENABLE()                       \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_ENCODER_TIM_INTERFACE TIM4
#define BOARD_ENCODER_TIM_CLK_ENABLE()                       \
    do {                                                     \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM4, ENABLE); \
    } while (0)

/**< TI12 四倍频模式下每格定位（Detent）对应的硬件计数增量（20 定位 EC11 为 4，30 定位可改为 2） */
#define BOARD_ENCODER_COUNTS_PER_DETENT 4

/* ==================== 执行器通道引脚（预留） ==================== */
/* 例如：BOARD_ACT_FAN / BOARD_ACT_PUMP / BOARD_ACT_LIGHT / BOARD_ACT_VALVE / BOARD_ACT_RELAY */

/* ==================== NVIC 中断优先级规划（PriorityGroup_2） ==================== */

#define BOARD_LORA_UART_PREEMPT_PRIO 0U
#define BOARD_LORA_UART_SUB_PRIO     0U
#define BOARD_LORA_TIM_PREEMPT_PRIO  1U
#define BOARD_LORA_TIM_SUB_PRIO      0U

#endif /* APP_BOARD_ACTUATOR_H */
