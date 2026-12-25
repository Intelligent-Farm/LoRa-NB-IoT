/**
 * @file    iwdg.h
 * @brief   STM32F10x 独立看门狗（IWDG）BSP 驱动接口
 */
#ifndef BSP_IWDG_H
#define BSP_IWDG_H

#include <stdint.h>

/**
 * @brief   初始化并启动独立看门狗（IWDG，基于内部 LSI ≈ 40kHz）
 * @param   timeout_ms : 看门狗超时时间（毫秒，有效范围 100 ~ 26000ms）
 * @retval  无
 * @note    内部会自动记录本次开机是否由看门狗复位触发并清除 RCC 复位标志。
 */
void iwdg_init(uint32_t timeout_ms);

/**
 * @brief   喂狗（重载 IWDG 计数器）
 * @param   无
 * @retval  无
 */
void iwdg_feed(void);

/**
 * @brief   查询本次开机是否由独立看门狗复位触发
 * @param   无
 * @retval  1 : 上次复位源自 IWDG 超时
 *          0 : 正常上电或外部/软件复位
 */
uint8_t iwdg_was_reset_by_watchdog(void);

#endif /* BSP_IWDG_H */
