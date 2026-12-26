/**
 * @file    delay.h
 * @brief   基于 SysTick 的毫秒/微秒延时与全局时基接口
 */
#ifndef BSP_DELAY_H
#define BSP_DELAY_H

#include "stm32f10x.h"

/**
 * @brief  初始化 SysTick 为 1 ms 滴答中断（使用 CMSIS 库函数）
 */
void systick_init(void);

/**
 * @brief  毫秒级阻塞延时
 * @param[in] ms 延时时长（单位：毫秒）
 * @note   不可在中断服务函数中调用
 */
void delay_ms(uint32_t ms);

/**
 * @brief  获取系统自启动以来的毫秒时间戳
 * @return 当前系统时间（单位：毫秒）
 */
uint32_t get_ms(void);

/**
 * @brief  获取系统自启动以来的微秒时间戳
 * @return 当前系统时间（单位：微秒）
 */
uint64_t get_us(void);

/**
 * @brief  微秒级阻塞延时
 * @param[in] us 延时时长（单位：微秒）
 */
void delay_us(uint32_t us);

#endif
