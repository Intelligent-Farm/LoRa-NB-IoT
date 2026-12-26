/**
 * @file    ph4052_adc.h
 * @brief   PH4052 酸碱度传感器 ADC 底层采样接口
 */
#ifndef DRIVERS_PH4052_ADC_H
#define DRIVERS_PH4052_ADC_H

#include <stddef.h>
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "adc.h"

/* ==================== 板级引脚与 ADC 映射（来源：board_node.h） ==================== */

#define PH4052_ADC_GPIO_PORT         BOARD_PH4052_ADC_GPIO_PORT
#define PH4052_ADC_GPIO_PIN          BOARD_PH4052_ADC_GPIO_PIN
#define PH4052_ADC_GPIO_CLK_ENABLE() BOARD_PH4052_ADC_GPIO_CLK_ENABLE()

#define PH4052_ADC_INTERFACE         BOARD_PH4052_ADC_INTERFACE
#define PH4052_ADC_CHANNEL           BOARD_PH4052_ADC_CHANNEL
#define PH4052_ADC_SAMPLE_TIME       BOARD_PH4052_ADC_SAMPLE_TIME
#define PH4052_ADC_CLK_ENABLE()      BOARD_PH4052_ADC_CLK_ENABLE()

#define PH4052_ADC_TIMEOUT        ADC_CALIB_TIMEOUT   /**< ADC 校准超时计数 */
#define PH4052_ADC_FILTER_SAMPLES ADC1_DMA_SAMPLE_NUM /**< 去极值平均滤波采样点数（16 样本） */

/* ==================== 错误码 ==================== */

#define PH4052_ADC_EOK   ADC_EOK   /**< 采样成功 */
#define PH4052_ADC_ERROR ADC_ERROR /**< 参数非法或 ADC 错误 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 PH4052 模拟输入 GPIO 与 ADC1 DMA 外设
 * @retval PH4052_ADC_EOK   初始化成功
 * @retval PH4052_ADC_ERROR ADC 初始化或校准失败
 */
uint8_t ph4052_adc_init(void);

/**
 * @brief  读取 PH4052 通道的 12 位去极值平均滤波 ADC 值（16 样本）
 * @param[out] value 滤波后 ADC 转换结果输出指针
 * @retval PH4052_ADC_EOK   读取成功
 * @retval PH4052_ADC_ERROR 参数非法或 ADC 未初始化
 */
uint8_t ph4052_adc_read(uint16_t *value);

#endif /* DRIVERS_PH4052_ADC_H */
