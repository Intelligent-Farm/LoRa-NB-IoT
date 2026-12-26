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

/**
 * @brief  初始化板载 LED 引脚为开漏输出（初始化前预置高电平保持熄灭）
 */
void led_init(void);

/**
 * @brief  非阻塞设置板载 LED 开关状态（低电平点亮）
 * @param[in] on 开关状态（非 0 点亮，0 熄灭）
 */
void led_set(uint8_t on);

/**
 * @brief  板载 LED 无限循环闪烁（用于致命错误停机指示）
 * @warning 本函数内部包含死循环，调用后永不返回
 */
void led0_toggle(void);

#endif /* DRIVERS_LED_H */
