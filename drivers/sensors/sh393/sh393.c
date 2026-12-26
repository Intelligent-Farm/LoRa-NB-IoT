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
    {
        return SH393_EINVAL;
    }

    if (sh393_adc_read(&adc_val) != SH393_ADC_EOK)
    {
        return SH393_ERROR;
    }

    if (adc_val > ADC_MAX_VALUE)
    {
        return SH393_ERROR;
    }

    /* LM393 分压电路（510k 上拉 + 探头下拉）：干燥阻值大 ADC 趋近 SH393_ADC_DRY(0%)，湿润趋近 SH393_ADC_WET(100%) */
    if (adc_val >= SH393_ADC_DRY)
    {
        *percent = 0.0f;
    }
    else if (adc_val <= SH393_ADC_WET)
    {
        *percent = 100.0f;
    }
    else
    {
        *percent = ((float)(SH393_ADC_DRY - adc_val) * 100.0f) /
                   (float)(SH393_ADC_DRY - SH393_ADC_WET);
    }

    return SH393_EOK;
}
