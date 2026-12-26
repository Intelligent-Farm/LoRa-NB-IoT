/**
 * @file    sh393_adc.c
 * @brief   SH393 模拟通道（ADC1_CH1）采样实现
 */
#include "sh393_adc.h"

static ADC_TypeDef *g_adc_handle = SH393_ADC_INTERFACE;

uint8_t sh393_adc_init(void)
{
    GPIO_InitTypeDef gpio;

    /* ─── 1. GPIO 初始化（模拟输入）─── */
    SH393_ADC_GPIO_CLK_ENABLE();
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = SH393_ADC_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AIN; /* 模拟输入模式断开数字施密特触发器，防止干扰模拟电压 */
    GPIO_Init(SH393_ADC_GPIO_PORT, &gpio);

    /* 2. 初始化 ADC 外设（如果尚未初始化） */
    if (adcx_init(g_adc_handle) != ADC_EOK)
        return SH393_ADC_ERROR;

    return SH393_ADC_EOK;
}

uint8_t sh393_adc_read(uint16_t *value)
{
    return adcx_get_value_filter(g_adc_handle, SH393_ADC_CHANNEL,
                                 SH393_ADC_SAMPLE_TIME, SH393_ADC_FILTER_SAMPLES, value);
}
