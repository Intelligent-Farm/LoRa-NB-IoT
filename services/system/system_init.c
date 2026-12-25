/**
 * @file    system_init.c
 * @brief   多角色共用系统与基础外设初始化实现
 */
#include "system_init.h"
#include "app_config.h"
#include "buzzer.h"
#include "delay.h"
#include "iwdg.h"
#include "key.h"
#include "led.h"
#include "oled.h"
#include "stm32f10x.h"
#include "sys.h"

/**
 * @brief   初始化 MCU 时钟、SysTick、独立看门狗与共用人机交互外设（OLED/LED/蜂鸣器/按键）
 * @param   无
 * @retval  无
 */
void system_common_init(void)
{
    /* 系统初始化 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    sys_stm32_clock_init(9); /* 72MHz */
    systick_init();

    /* 启用独立看门狗（记录复位源并在后续各初始化与主循环按节拍喂狗） */
    iwdg_init(APP_IWDG_TIMEOUT_MS);

    /* 外设初始化 */
    oled_init();
    led_init();
    buzzer_init();
    key_init();
    iwdg_feed();
}
