/**
 * @file    ph4052.c
 * @brief   PH4052 酸碱度传感器线性校准与换算驱动实现
 */
#include "ph4052.h"

uint8_t ph4052_init(void)
{
    if (ph4052_adc_init() != PH4052_ADC_EOK)
        return PH4052_ERROR;

    return PH4052_EOK;
}

uint8_t ph4052_measure(float *ph_out)
{
    uint16_t adc_val;
    float voltage;

    if (ph_out == NULL)
        return PH4052_ERROR;

    if (ph4052_adc_read(&adc_val) != PH4052_ADC_EOK)
        return PH4052_ERROR;

    voltage = (adc_val / 4096.0f) * 3.3f;

    /* 仅用 25°C 校准系数换算 */
    *ph_out = PH_SLOPE * voltage + PH_INTERCEPT;

    if (*ph_out > 14.0f)
        *ph_out = 14.0f;
    if (*ph_out < 0.0f)
        *ph_out = 0.0f;

    return PH4052_EOK;
}
