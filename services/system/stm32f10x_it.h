/**
 * @file    stm32f10x_it.h
 * @brief   STM32F10x Cortex-M3 核心异常与系统滴答中断服务函数声明
 */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef SERVICES_STM32F10X_IT_H
#define SERVICES_STM32F10X_IT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f10x.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */

/**
 * @brief  不可屏蔽中断（NMI）异常处理函数
 */
void NMI_Handler(void);

/**
 * @brief  硬件错误（HardFault）异常处理函数
 */
void HardFault_Handler(void);

/**
 * @brief  存储管理错误（MemManage）异常处理函数
 */
void MemManage_Handler(void);

/**
 * @brief  总线错误（BusFault）异常处理函数
 */
void BusFault_Handler(void);

/**
 * @brief  用法错误（UsageFault）异常处理函数
 */
void UsageFault_Handler(void);

/**
 * @brief  系统服务调用（SVCall）异常处理函数
 */
void SVC_Handler(void);

/**
 * @brief  调试监视器（DebugMon）异常处理函数
 */
void DebugMon_Handler(void);

/**
 * @brief  可挂起系统调用（PendSV）异常处理函数
 */
void PendSV_Handler(void);

/**
 * @brief  1 ms 系统滴答（SysTick）中断服务函数，递增全局时基并驱动按键消抖采样
 */
void SysTick_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* SERVICES_STM32F10X_IT_H */
