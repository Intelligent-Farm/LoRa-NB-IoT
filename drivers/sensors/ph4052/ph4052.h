/**
 * @file    ph4052.h
 * @brief   PH4052 酸碱度传感器驱动接口
 */
#ifndef DRIVERS_PH4052_H
#define DRIVERS_PH4052_H

#include "stm32f10x.h"
#include "ph4052_adc.h"

/* ────────── 错误码 ────────── */
#define PH4052_EOK   0 /**< 操作成功 */
#define PH4052_ERROR 1 /**< 参数错误或 ADC 采样失败 */

/* ────────── 校准系数（25°C 基准） ────────── */
#define PH_SLOPE     (-5.7541f)
#define PH_INTERCEPT 16.654f

/**
 * @brief  初始化 PH4052 酸碱度传感器（初始化其 ADC 采样通道）
 * @retval PH4052_EOK   初始化成功
 * @retval PH4052_ERROR ADC 初始化失败
 */
uint8_t ph4052_init(void);

/**
 * @brief  执行一次土壤 pH 值测量（25°C 线性标定，输出裁剪至 0.0 ~ 14.0）
 * @param[out] ph_out pH 值输出指针（有效范围 0.00 ~ 14.00）
 * @retval PH4052_EOK   测量成功
 * @retval PH4052_ERROR 输出指针为空或 ADC 读取失败
 * @note   换算公式：pH = PH_SLOPE * voltage + PH_INTERCEPT，其中 voltage = adc_val / 4096.0 * 3.3（未做温度补偿）
 */
uint8_t ph4052_measure(float *ph_out);

#endif
