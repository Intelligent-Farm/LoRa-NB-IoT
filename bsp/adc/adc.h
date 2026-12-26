/**
 * @file    adc.h
 * @brief   STM32F10x 片上 ADC1 通用单通道采样 BSP 接口
 */
#ifndef _ADCX_H_
#define _ADCX_H_

#include <stddef.h>
#include "stm32f10x.h" // Device header
#include "stm32f10x_dma.h"
#include "delay.h"

/* ────────── ADC1 DMA 采样配置（CH0: PA0/PH4052, CH1: PA1/SH393）────────── */
#define ADC1_DMA_CH_NUM     2U    /**< DMA 扫描通道数 */
#define ADC1_DMA_SAMPLE_NUM 16U   /**< 每通道环形缓存样本数（兼容 n = 4 ~ 16） */
#define ADC_MAX_VALUE       4095U /**< 12 位 ADC 满量程码值 */

/* ────────── ADC 超时宏（单位：循环次数，每循环 delay_us(10)）────────── */
#define ADC_CALIB_TIMEOUT   10000U /**< 校准超时（约 100 ms） */
#define ADC_SAMPLE_TIMEOUT  1000U  /**< 单次采样/DMA 首轮填满超时（约 10 ms） */

/* ────────── 错误码 ────────── */
#define ADC_EOK   0 /**< 操作成功 */
#define ADC_ERROR 1 /**< 参数错误、未初始化或校准超时 */

/**
 * @brief  初始化 ADC1 + DMA1_Channel1 双通道连续扫描模式（带校准超时保护）
 * @param[in] ADCx ADC 外设句柄（当前 DMA 方案固定支持 ADC1）
 * @retval ADC_EOK   初始化成功
 * @retval ADC_ERROR 参数错误或校准超时
 */
uint8_t adcx_init(ADC_TypeDef *ADCx);

/**
 * @brief  从 ADC1 DMA 缓冲区直接读取单次样本（非阻塞）
 * @param[in]  ADCx           ADC 外设句柄（固定 ADC1）
 * @param[in]  ADC_Channel    通道号（ADC_Channel_0 / ADC_Channel_1）
 * @param[in]  ADC_SampleTime 采样周期（初始化时已统一配置为 239.5，保留参数兼容）
 * @param[out] value          12 位转换结果输出指针
 * @retval ADC_EOK   读取成功
 * @retval ADC_ERROR 参数错误或未初始化
 */
uint8_t adcx_get_value(ADC_TypeDef *ADCx, uint8_t ADC_Channel, uint8_t ADC_SampleTime, uint16_t *value);

/**
 * @brief  从 ADC1 DMA 环形缓冲区读取 n 个样本并执行去极值平均滤波（非阻塞）
 * @param[in]  ADCx           ADC 外设句柄（固定 ADC1）
 * @param[in]  ADC_Channel    通道号（ADC_Channel_0 / ADC_Channel_1）
 * @param[in]  ADC_SampleTime 采样周期（初始化时已统一配置为 239.5，保留参数兼容）
 * @param[in]  n              采样次数，有效范围为 4 ~ 16 次
 * @param[out] value          12 位滤波后转换结果输出指针
 * @retval ADC_EOK   读取成功
 * @retval ADC_ERROR 参数越界、未初始化或空指针
 * @note   滤波逻辑会自动剔除排序后的一个最大值和一个最小值，再对剩余的 (n-2) 个样本取平均
 */
uint8_t adcx_get_value_filter(ADC_TypeDef *ADCx, uint8_t ADC_Channel, uint8_t ADC_SampleTime, uint8_t n, uint16_t *value);

#endif
