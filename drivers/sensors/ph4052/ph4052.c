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

uint8_t ph4052_measure_compensated(float temp_celsius, float *ph_out)
{
    uint16_t adc_val;
    float voltage;
    float ph_val;

    if (ph_out == NULL)
    {
        return PH4052_EINVAL;
    }

    if (ph4052_adc_read(&adc_val) != PH4052_ADC_EOK)
    {
        return PH4052_ERROR;
    }

    if (adc_val > ADC_MAX_VALUE)
    {
        return PH4052_ERROR;
    }

    voltage = ((float)adc_val / PH4052_ADC_FULL_SCALE) * PH4052_ADC_VREF;

    /* 1. 基于 25℃ 3.3V ADC 标定曲线计算基准 pH 值 */
    ph_val = PH_SLOPE * voltage + PH_INTERCEPT;

    /* 2. 在电极额定测温范围（0 ~ 60℃）内应用能斯特斜率温度补偿（等电位点 pH 7.0） */
    if (temp_celsius >= PH4052_TEMP_MIN_C && temp_celsius <= PH4052_TEMP_MAX_C)
    {
        float ref_kelvin = PH4052_REF_TEMP_C + PH4052_KELVIN_OFFSET;
        float meas_kelvin = temp_celsius + PH4052_KELVIN_OFFSET;
        ph_val = PH4052_ISOPOTENTIAL_PH +
                 (ph_val - PH4052_ISOPOTENTIAL_PH) * (ref_kelvin / meas_kelvin);
    }

    /* 3. 裁剪至电极标称量程 [0.0, 14.0] */
    if (ph_val > PH4052_PH_MAX)
    {
        ph_val = PH4052_PH_MAX;
    }
    else if (ph_val < PH4052_PH_MIN)
    {
        ph_val = PH4052_PH_MIN;
    }

    *ph_out = ph_val;
    return PH4052_EOK;
}

uint8_t ph4052_measure(float *ph_out)
{
    return ph4052_measure_compensated(PH4052_REF_TEMP_C, ph_out);
}
