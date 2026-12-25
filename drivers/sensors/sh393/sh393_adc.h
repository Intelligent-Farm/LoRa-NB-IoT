/**
 * @file    sh393_adc.h
 * @brief   SH393 土壤湿度传感器 ADC 底层采样接口
 */
#ifndef DRIVERS_SH393_ADC_H
#define DRIVERS_SH393_ADC_H

#include <stddef.h>
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "adc.h"

/* ==================== 板级引脚与 ADC 映射（来源：board_node.h） ==================== */

#define SH393_ADC_GPIO_PORT         BOARD_SH393_ADC_GPIO_PORT
#define SH393_ADC_GPIO_PIN          BOARD_SH393_ADC_GPIO_PIN
#define SH393_ADC_GPIO_CLK_ENABLE() BOARD_SH393_ADC_GPIO_CLK_ENABLE()

#define SH393_ADC_INTERFACE         BOARD_SH393_ADC_INTERFACE
#define SH393_ADC_CHANNEL           BOARD_SH393_ADC_CHANNEL
#define SH393_ADC_SAMPLE_TIME       BOARD_SH393_ADC_SAMPLE_TIME
#define SH393_ADC_CLK_ENABLE()      BOARD_SH393_ADC_CLK_ENABLE()

#define SH393_ADC_TIMEOUT           ADC_CALIB_TIMEOUT

/* ==================== 错误码 ==================== */

#define SH393_ADC_EOK   ADC_EOK
#define SH393_ADC_ERROR ADC_ERROR

/* ==================== 对外接口 ==================== */

uint8_t sh393_adc_init(void);
uint8_t sh393_adc_read(uint16_t *value);

#endif /* DRIVERS_SH393_ADC_H */
