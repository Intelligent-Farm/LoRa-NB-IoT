/**
 * @file    sh393.h
 * @brief   SH393 土壤湿度传感器驱动接口
 */
#ifndef DRIVERS_SH393_H
#define DRIVERS_SH393_H

#include "stm32f10x.h"
#include "sh393_adc.h" /* 底层 ADC 驱动 */

/* ────────── 传感器专属错误码 ────────── */
#define SH393_EOK    0U /**< 操作成功 */
#define SH393_ERROR  1U /**< ADC 采样失败或采样码越界 */
#define SH393_EINVAL 2U /**< 参数非法（空指针） */

/* ────────── 两点标定参数（LM393 510k 上拉分压：干燥高阻->高电压，湿润低阻->低电压） ────────── */
#define SH393_ADC_DRY 4095U /**< 完全干燥（空气中）标定 ADC 码值（对应 0.0%） */
#define SH393_ADC_WET 0U    /**< 完全湿润（浸水饱和）标定 ADC 码值（对应 100.0%） */

#if (SH393_ADC_DRY <= SH393_ADC_WET)
#error "SH393_ADC_DRY must be greater than SH393_ADC_WET"
#endif

/* ────────── 函数声明 ────────── */

/**
 * @brief  初始化 SH393 土壤湿度传感器（初始化其 ADC 采样通道）
 * @retval SH393_EOK   初始化成功
 * @retval SH393_ERROR ADC 初始化失败
 */
uint8_t sh393_init(void);

/**
 * @brief  测量土壤湿度百分比（两点线性标定，输出裁剪至 0.0 ~ 100.0 %）
 * @param[out] percent 土壤湿度百分比输出指针（单位：%）
 * @retval SH393_EOK    测量成功
 * @retval SH393_EINVAL 输出指针为空
 * @retval SH393_ERROR  ADC 读取失败或码值超出 12 位满量程
 * @note   换算公式：percent = (SH393_ADC_DRY - adc_val) * 100.0f / (SH393_ADC_DRY - SH393_ADC_WET)
 */
uint8_t sh393_measure(float *percent);

#endif /* DRIVERS_SH393_H */
