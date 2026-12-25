/**
 * @file    system_init.h
 * @brief   多角色共用系统与基础外设初始化接口
 */
#ifndef SYSTEM_INIT_H
#define SYSTEM_INIT_H

/**
 * @brief   初始化 MCU 时钟、SysTick 与共用人机交互外设（OLED/LED/蜂鸣器/按键）
 * @param   无
 * @retval  无
 */
void system_common_init(void);

#endif /* SYSTEM_INIT_H */
