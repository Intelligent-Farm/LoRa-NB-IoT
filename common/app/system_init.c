/**
 * @file    system_init.c
 * @brief   多角色共用系统与基础外设初始化实现
 */
#include "system_init.h"
#include "stm32f10x.h"
#include "sys.h"
#include "delay.h"
#include "oled.h"
#include "led.h"
#include "buzzer.h"
#include "key.h"

/**
 * @brief   初始化 MCU 时钟、SysTick 与共用人机交互外设（OLED/LED/蜂鸣器/按键）
 * @param   无
 * @retval  无
 */
void system_common_init(void)
{
    /* 系统初始化 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    sys_stm32_clock_init(9);        /* 72MHz */
    systick_init();

    /* 外设初始化 */
    oled_init();
    led_init();
    buzzer_init();
    key_init();
}
