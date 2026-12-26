/**
 * @file    ph4052.h
 * @brief   PH4052 酸碱度传感器驱动接口
 */
#ifndef DRIVERS_PH4052_H
#define DRIVERS_PH4052_H

#include "stm32f10x.h"
#include "ph4052_adc.h"

/* ────────── 错误码 ────────── */
#define PH4052_EOK    0U /**< 操作成功 */
#define PH4052_ERROR  1U /**< ADC 采样失败或采样码越界 */
#define PH4052_EINVAL 2U /**< 参数非法（空指针） */

/* ────────── 校准与电气参数（来源：PH 传感器模块用户手册 3.3V ADC 标定曲线） ────────── */
#define PH_SLOPE               (-5.7541f) /**< 3.3V 系统 25℃ 线性拟合斜率（pH / V） */
#define PH_INTERCEPT           16.654f    /**< 3.3V 系统 25℃ 线性拟合截距（pH） */
#define PH4052_ADC_VREF        3.3f       /**< STM32F103 ADC 参考电压（V） */
#define PH4052_ADC_FULL_SCALE  4095.0f    /**< 12 位 ADC 满量程码值 */
#define PH4052_PH_MIN          0.0f       /**< 标称测量下限（pH） */
#define PH4052_PH_MAX          14.0f      /**< 标称测量上限（pH） */
#define PH4052_ISOPOTENTIAL_PH 7.0f       /**< E-201-C 电极等电位点（0 mV 对应 pH 7.0） */
#define PH4052_REF_TEMP_C      25.0f      /**< 标准标定基准温度（℃） */
#define PH4052_TEMP_MIN_C      0.0f       /**< 电极标称最低工作温度（℃） */
#define PH4052_TEMP_MAX_C      60.0f      /**< 电极标称最高工作温度（℃） */
#define PH4052_KELVIN_OFFSET   273.15f    /**< 摄氏度转开尔文偏移量（K） */

/**
 * @brief  初始化 PH4052 酸碱度传感器（初始化其 ADC 采样通道）
 * @retval PH4052_EOK   初始化成功
 * @retval PH4052_ERROR ADC 初始化失败
 */
uint8_t ph4052_init(void);

/**
 * @brief  执行一次带能斯特斜率温度补偿的 pH 值测量（输出裁剪至 0.0 ~ 14.0）
 * @param[in]  temp_celsius 当前环境/溶液温度（单位：℃；超出 0 ~ 60℃ 时回退 25℃ 基准）
 * @param[out] ph_out       pH 值输出指针（有效范围 0.00 ~ 14.00）
 * @retval PH4052_EOK    测量成功
 * @retval PH4052_EINVAL 输出指针为空
 * @retval PH4052_ERROR  ADC 读取失败或码值超出 12 位满量程
 * @note   补偿公式：pH(T) = 7.0 + (pH25 - 7.0) * (298.15 / (T + 273.15))
 */
uint8_t ph4052_measure_compensated(float temp_celsius, float *ph_out);

/**
 * @brief  执行一次 25℃ 基准土壤 pH 值测量（输出裁剪至 0.0 ~ 14.0）
 * @param[out] ph_out pH 值输出指针（有效范围 0.00 ~ 14.00）
 * @retval PH4052_EOK    测量成功
 * @retval PH4052_EINVAL 输出指针为空
 * @retval PH4052_ERROR  ADC 读取失败或码值超出 12 位满量程
 * @note   等价于以 25℃ 基准温度调用 ph4052_measure_compensated()
 */
uint8_t ph4052_measure(float *ph_out);

#endif
