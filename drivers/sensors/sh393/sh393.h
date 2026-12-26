/**
 * @file    sh393.h
 * @brief   SH393 土壤湿度传感器驱动接口
 */
#ifndef DRIVERS_SH393_H
#define DRIVERS_SH393_H

#include "stm32f10x.h"
#include "sh393_adc.h" /* 底层 ADC 驱动 */

/* ────────── 传感器专属错误码 ────────── */
#define SH393_EOK   0 /**< 操作成功 */
#define SH393_ERROR 1 /**< 参数错误或 ADC 采样失败 */

/* ────────── 函数声明 ────────── */

/**
 * @brief  初始化 SH393 土壤湿度传感器（初始化其 ADC 采样通道）
 * @retval SH393_EOK   初始化成功
 * @retval SH393_ERROR ADC 初始化失败
 */
uint8_t sh393_init(void);

/**
 * @brief  测量土壤湿度百分比（线性标定，输出裁剪至 0.0 ~ 100.0 %）
 * @param[out] percent 土壤湿度百分比输出指针（单位：%）
 * @retval SH393_EOK   测量成功
 * @retval SH393_ERROR 输出指针为空或 ADC 读取失败
 * @note   换算公式：percent = 100.0f - (adc_val / 40.96f)
 */
uint8_t sh393_measure(float *percent);

#endif /* DRIVERS_SH393_H */
