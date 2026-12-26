/**
 * @file    stm32f10x_it.c
 * @brief   STM32F10x Cortex-M3 核心异常与 SysTick 1 ms 中断服务函数实现
 */

/* Includes ------------------------------------------------------------------*/
#include "stm32f10x_it.h"
#include "key.h"

/* ==================== Cortex-M3 核心异常处理 ==================== */

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    /* Go to infinite loop when Hard Fault exception occurs */
    while (1)
    {
    }
}

void MemManage_Handler(void)
{
    /* Go to infinite loop when Memory Manage exception occurs */
    while (1)
    {
    }
}

void BusFault_Handler(void)
{
    /* Go to infinite loop when Bus Fault exception occurs */
    while (1)
    {
    }
}

void UsageFault_Handler(void)
{
    /* Go to infinite loop when Usage Fault exception occurs */
    while (1)
    {
    }
}

#ifndef RTE_CMSIS_RTOS_RTX
void SVC_Handler(void)
{
}
#endif

void DebugMon_Handler(void)
{
}

#ifndef RTE_CMSIS_RTOS_RTX
void PendSV_Handler(void)
{
}
#endif

/* ==================== 外设与系统滴答中断服务 ==================== */

extern __IO uint32_t ulTicks;

void SysTick_Handler(void)
{
    ulTicks++;
    key_tick_1ms(ulTicks);
}
