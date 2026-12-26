/**
 * @file    ph4052_adc.c
 * @brief   PH4052 模拟通道（ADC1_CH0）采样实现
 */
#include "ph4052_adc.h"

static ADC_TypeDef *g_adc_handle = PH4052_ADC_INTERFACE;

uint8_t ph4052_adc_init(void)
{
    GPIO_InitTypeDef gpio;

    /* ─── 1. GPIO 初始化（模拟输入）─── */
    PH4052_ADC_GPIO_CLK_ENABLE();
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = PH4052_ADC_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AIN; /* 模拟输入模式断开数字施密特触发器，防止干扰模拟电压 */
    GPIO_Init(PH4052_ADC_GPIO_PORT, &gpio);

    /* 2. 初始化 ADC 外设（如果尚未初始化） */
    if (adcx_init(g_adc_handle) != ADC_EOK)
        return PH4052_ADC_ERROR;

    return PH4052_ADC_EOK;
}

uint8_t ph4052_adc_read(uint16_t *value)
{
    return adcx_get_value_filter(g_adc_handle, PH4052_ADC_CHANNEL,
                                 PH4052_ADC_SAMPLE_TIME, PH4052_ADC_FILTER_SAMPLES, value);
}
