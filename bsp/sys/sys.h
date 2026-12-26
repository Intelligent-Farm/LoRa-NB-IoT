/**
 * @file    sys.h
 * @brief   STM32F10x 系统时钟（72MHz）与核心控制 BSP 接口
 */
#ifndef BSP_SYS_H
#define BSP_SYS_H

#include "stm32f10x.h"

/**
 * @brief  定义系统是否支持实时操作系统（0：不支持 OS，1：支持 OS）
 */
#define SYS_SUPPORT_OS 0

/* ==================== 函数声明 ==================== */

/**
 * @brief  设置中断向量表偏移地址
 * @param[in] baseaddr 向量表基址
 * @param[in] offset   偏移量（必须为 0 或 0x200 的整数倍，低 9 位保留）
 */
void sys_nvic_set_vector_table(uint32_t baseaddr, uint32_t offset);

/**
 * @brief  进入 STM32 待机（Standby）低功耗模式
 */
void sys_standby(void);

/**
 * @brief  执行内核系统软复位
 */
void sys_soft_reset(void);

/**
 * @brief  预留时钟配置函数声明（当前未实现，实际配置请调用 sys_stm32_clock_init）
 * @param[in] plln PLL 倍频系数（2 ~ 16）
 * @retval 0 成功
 * @retval 1 失败
 */
uint8_t sys_clock_set(uint32_t plln);

/**
 * @brief  初始化 STM32F10x 系统时钟（HSE + PLL）
 * @param[in] plln PLL 倍频系数，有效取值范围 2 ~ 16（8 MHz HSE 下取 9 得 72 MHz）
 * @note   中断向量表位置已在启动阶段由 SystemInit() 初始化
 */
void sys_stm32_clock_init(uint32_t plln);

/* 以下为内核汇编辅助函数 */

/**
 * @brief  执行 WFI 指令使 CPU 进入睡眠状态，等待中断唤醒
 */
void sys_wfi_set(void);

/**
 * @brief  关闭除 Fault 与 NMI 外的全部可屏蔽中断
 */
void sys_intx_disable(void);

/**
 * @brief  开启全部可屏蔽中断
 */
void sys_intx_enable(void);

/**
 * @brief  设置主堆栈指针（MSP）栈顶地址
 * @param[in] addr 目标栈顶地址
 */
void sys_msr_msp(uint32_t addr);

#endif
