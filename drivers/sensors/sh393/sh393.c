/**
 * @file    sh393.c
 * @brief   SH393 土壤湿度传感器采样与百分比换算驱动实现
 */
#include "sh393.h"

uint8_t sh393_init(void)
{
    if (sh393_adc_init() != SH393_ADC_EOK)
        return SH393_ERROR;
    return SH393_EOK;
}

uint8_t sh393_measure(float *percent)
{
    uint16_t adc_val;

    if (percent == NULL)
        return SH393_ERROR;

    if (sh393_adc_read(&adc_val) != SH393_ADC_EOK)
        return SH393_ERROR;

    /* 核心公式：湿度(%) = 100 - (ADC平均值 / 40.96)
       推导：ADC=4095 → 0%，ADC=0 → 100%
       注意：40.96 = 4095 / 100，但直接用 40.96 更准确 */
    *percent = 100.0f - (adc_val / 40.96f);

    /* 边界裁剪 */
    if (*percent < 0.0f)
        *percent = 0.0f;
    if (*percent > 100.0f)
        *percent = 100.0f;

    return SH393_EOK;
}
