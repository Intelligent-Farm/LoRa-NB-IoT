/**
 * @file    led.h
 * @brief   板载 LED 驱动接口（低电平点亮；网关端因 PC13 复用给 NB-IoT 供电严禁在主循环调用）
 */
#ifndef DRIVERS_LED_H
#define DRIVERS_LED_H

#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"

/* ==================== 板级引脚映射（来源：board_*.h） ==================== */

#define LED_GPIO_PORT         BOARD_LED_GPIO_PORT
#define LED_GPIO_PIN          BOARD_LED_GPIO_PIN
#define LED_GPIO_CLK_ENABLE() BOARD_LED_GPIO_CLK_ENABLE()

/* ==================== 对外接口 ==================== */

void led_init(void);
void led_set(uint8_t on);
void led0_toggle(void);

#endif /* DRIVERS_LED_H */
