/**
 * @file    system_init.h
 * @brief   多角色共用系统与基础外设初始化接口
 */
#ifndef SYSTEM_INIT_H
#define SYSTEM_INIT_H

/**
 * @brief  初始化 MCU 时钟（72 MHz）、SysTick、独立看门狗与共用人机交互外设（OLED/LED/蜂鸣器/按键）
 * @note   必须在进入各角色业务主循环前调用一次
 */
void system_common_init(void);

#endif /* SYSTEM_INIT_H */
