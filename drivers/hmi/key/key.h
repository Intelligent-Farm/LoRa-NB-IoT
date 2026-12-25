/**
 * @file    key.h
 * @brief   非阻塞按键状态机与 1ms 中断消抖锁存接口
 */
#ifndef DRIVERS_KEY_H
#define DRIVERS_KEY_H

#include "stm32f10x.h"
#include "board_config.h"
#include "sys.h"
#include "delay.h"

/* ==================== 板级引脚映射（来源：board_*.h） ==================== */

#define KEY0_GPIO_PORT         BOARD_KEY0_GPIO_PORT
#define KEY0_GPIO_PIN          BOARD_KEY0_GPIO_PIN
#define KEY0_GPIO_CLK_ENABLE() BOARD_KEY0_GPIO_CLK_ENABLE()

#define KEY1_GPIO_PORT         BOARD_KEY1_GPIO_PORT
#define KEY1_GPIO_PIN          BOARD_KEY1_GPIO_PIN
#define KEY1_GPIO_CLK_ENABLE() BOARD_KEY1_GPIO_CLK_ENABLE()

/* ==================== 按键电平与事件定义 ==================== */

#define KEY0      GPIO_ReadInputDataBit(KEY0_GPIO_PORT, KEY0_GPIO_PIN)
#define KEY1      GPIO_ReadInputDataBit(KEY1_GPIO_PORT, KEY1_GPIO_PIN)

#define KEY0_PRES 1 /* KEY0 按下 */
#define KEY1_PRES 2 /* KEY1 按下 */

/* 非阻塞按键状态机 */
typedef enum {
    KS_IDLE = 0,
    KS_PRESS_DEBOUNCE,
    KS_PRESSED,
    KS_RELEASE_DEBOUNCE
} key_state_t;

/* ==================== 对外接口 ==================== */

void key_init(void);
uint8_t key_scan_noblock(uint32_t now_ms);
void key_tick_1ms(uint32_t now_ms);
uint8_t key_pop_event(void);

#endif /* DRIVERS_KEY_H */
