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

#define KEY0_PRES 1 /**< KEY0 按下键值 */
#define KEY1_PRES 2 /**< KEY1 按下键值 */

/**
 * @brief  非阻塞按键消抖状态机状态
 */
typedef enum {
    KS_IDLE = 0,         /**< 空闲态 */
    KS_PRESS_DEBOUNCE,   /**< 按下消抖态 */
    KS_PRESSED,          /**< 已按下等待释放态 */
    KS_RELEASE_DEBOUNCE  /**< 释放消抖态 */
} key_state_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化按键 GPIO、消抖状态机及中断事件队列
 */
void key_init(void);

/**
 * @brief  非阻塞按键消抖状态机推进函数（释放后触发一次键值）
 * @param[in] now_ms 当前系统毫秒时间戳（如 get_ms() 返回值）
 * @retval KEY0_PRES 检测到 KEY0 有效单击
 * @retval KEY1_PRES 检测到 KEY1 有效单击
 * @retval 0         当前无有效按键事件
 */
uint8_t key_scan_noblock(uint32_t now_ms);

/**
 * @brief  1 ms 定时中断入口：采样按键并将有效事件锁存入环形队列
 * @param[in] now_ms 当前系统毫秒时间戳
 */
void key_tick_1ms(uint32_t now_ms);

/**
 * @brief  从中断锁存队列中弹出一个按键事件（供主循环调用）
 * @retval KEY0_PRES KEY0 按键事件
 * @retval KEY1_PRES KEY1 按键事件
 * @retval 0         队列为空（无事件）
 */
uint8_t key_pop_event(void);

#endif /* DRIVERS_KEY_H */
