/**
 * @file    board_node.h
 * @brief   采集节点（DEVICE_NODE）板级硬件引脚、外设接口与 NVIC 中断优先级总表
 * @note    修改采集端任意硬件接线或外设编号时，仅需改动本文件。
 */
#ifndef APP_BOARD_NODE_H
#define APP_BOARD_NODE_H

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

/* 板载 LED（PC13，低电平点亮；状态指示） */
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

/* ==================== 传感器 1：BH1750 光照强度（I2C1 + PB5 ADDR） ==================== */

#define BOARD_BH1750_ADDR_GPIO_PORT GPIOB
#define BOARD_BH1750_ADDR_GPIO_PIN  GPIO_Pin_5
#define BOARD_BH1750_ADDR_GPIO_CLK_ENABLE()                   \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_BH1750_I2C_SCL_GPIO_PORT GPIOB
#define BOARD_BH1750_I2C_SCL_GPIO_PIN  GPIO_Pin_6
#define BOARD_BH1750_I2C_SCL_GPIO_CLK_ENABLE()                \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_BH1750_I2C_SDA_GPIO_PORT GPIOB
#define BOARD_BH1750_I2C_SDA_GPIO_PIN  GPIO_Pin_7
#define BOARD_BH1750_I2C_SDA_GPIO_CLK_ENABLE()                \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_BH1750_I2C_INTERFACE I2C1
#define BOARD_BH1750_I2C_CLK_ENABLE()                        \
    do {                                                     \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE); \
    } while (0)

/* ==================== 传感器 2：SHT30 空气温湿度（I2C2：PB10/PB11） ==================== */

#define BOARD_SHT30_I2C_SCL_GPIO_PORT GPIOB
#define BOARD_SHT30_I2C_SCL_GPIO_PIN  GPIO_Pin_10
#define BOARD_SHT30_I2C_SCL_GPIO_CLK_ENABLE()                 \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_SHT30_I2C_SDA_GPIO_PORT GPIOB
#define BOARD_SHT30_I2C_SDA_GPIO_PIN  GPIO_Pin_11
#define BOARD_SHT30_I2C_SDA_GPIO_CLK_ENABLE()                 \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); \
    } while (0)

#define BOARD_SHT30_I2C_INTERFACE I2C2
#define BOARD_SHT30_I2C_CLK_ENABLE()                         \
    do {                                                     \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C2, ENABLE); \
    } while (0)

/* ==================== 传感器 3：JW01 二氧化碳（USART2 + TIM2：PA2/PA3） ==================== */

#define BOARD_JW01_UART_TX_GPIO_PORT GPIOA
#define BOARD_JW01_UART_TX_GPIO_PIN  GPIO_Pin_2
#define BOARD_JW01_UART_TX_GPIO_CLK_ENABLE()                  \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)

#define BOARD_JW01_UART_RX_GPIO_PORT GPIOA
#define BOARD_JW01_UART_RX_GPIO_PIN  GPIO_Pin_3
#define BOARD_JW01_UART_RX_GPIO_CLK_ENABLE()                  \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)

#define BOARD_JW01_UART_INTERFACE  USART2
#define BOARD_JW01_UART_IRQn       USART2_IRQn
#define BOARD_JW01_UART_IRQHandler USART2_IRQHandler
#define BOARD_JW01_UART_CLK_ENABLE()                           \
    do {                                                       \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE); \
    } while (0)
#define BOARD_JW01_UART_DEINIT()                 \
    do {                                         \
        USART_DeInit(BOARD_JW01_UART_INTERFACE); \
    } while (0)

#define BOARD_JW01_TIM_INTERFACE  TIM2
#define BOARD_JW01_TIM_IRQn       TIM2_IRQn
#define BOARD_JW01_TIM_IRQHandler TIM2_IRQHandler
#define BOARD_JW01_TIM_CLK_ENABLE()                          \
    do {                                                     \
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE); \
    } while (0)
#define BOARD_JW01_TIM_PRESCALER 7200U

/* ==================== 传感器 4/5：PH4052 与 SH393（ADC1 CH0/CH1：PA0/PA1） ==================== */

#define BOARD_PH4052_ADC_GPIO_PORT GPIOA
#define BOARD_PH4052_ADC_GPIO_PIN  GPIO_Pin_0
#define BOARD_PH4052_ADC_GPIO_CLK_ENABLE()                    \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)
#define BOARD_PH4052_ADC_INTERFACE   ADC1
#define BOARD_PH4052_ADC_CHANNEL     ADC_Channel_0
#define BOARD_PH4052_ADC_SAMPLE_TIME ADC_SampleTime_239Cycles5
#define BOARD_PH4052_ADC_CLK_ENABLE()                        \
    do {                                                     \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE); \
    } while (0)

#define BOARD_SH393_ADC_GPIO_PORT GPIOA
#define BOARD_SH393_ADC_GPIO_PIN  GPIO_Pin_1
#define BOARD_SH393_ADC_GPIO_CLK_ENABLE()                     \
    do {                                                      \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE); \
    } while (0)
#define BOARD_SH393_ADC_INTERFACE   ADC1
#define BOARD_SH393_ADC_CHANNEL     ADC_Channel_1
#define BOARD_SH393_ADC_SAMPLE_TIME ADC_SampleTime_239Cycles5
#define BOARD_SH393_ADC_CLK_ENABLE()                         \
    do {                                                     \
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE); \
    } while (0)

/* ==================== NVIC 中断优先级规划（PriorityGroup_2：抢占 0~3，响应 0~3） ==================== */

/* 串口单字节接收优先级严格高于对应断帧定时器，防止字节被超时中断打断 */
#define BOARD_LORA_UART_PREEMPT_PRIO 0U
#define BOARD_LORA_UART_SUB_PRIO     0U
#define BOARD_LORA_TIM_PREEMPT_PRIO  1U
#define BOARD_LORA_TIM_SUB_PRIO      0U

#define BOARD_JW01_UART_PREEMPT_PRIO 1U
#define BOARD_JW01_UART_SUB_PRIO     0U
#define BOARD_JW01_TIM_PREEMPT_PRIO  2U
#define BOARD_JW01_TIM_SUB_PRIO      0U

#endif /* APP_BOARD_NODE_H */
