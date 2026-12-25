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

#define PH4052_ADC_TIMEOUT           ADC_CALIB_TIMEOUT

/* ==================== 错误码 ==================== */

#define PH4052_ADC_EOK   ADC_EOK
#define PH4052_ADC_ERROR ADC_ERROR

/* ==================== 对外接口 ==================== */

uint8_t ph4052_adc_init(void);
uint8_t ph4052_adc_read(uint16_t *value);

#endif /* DRIVERS_PH4052_ADC_H */
