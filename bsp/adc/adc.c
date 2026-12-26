/**
 * @file    adc.c
 * @brief   STM32F10x 片上 ADC1 通用单通道采样 BSP 实现
 */
#include "adc.h"

/* DMA1_Channel1 循环写入缓冲区：[样本序号 0~15][通道列 0:CH0(PA0), 1:CH1(PA1)] */
static volatile uint16_t g_adc1_dma_buf[ADC1_DMA_SAMPLE_NUM][ADC1_DMA_CH_NUM];
static uint8_t g_adc1_inited = 0U;

/**
 * @brief  等待 DMA1_Channel1 完成一整轮 16 样本双通道循环填充（带超时保护）
 * @retval ADC_EOK   完整一轮 DMA 搬运完成
 * @retval ADC_ERROR 等待超时
 */
static uint8_t adc1_wait_dma_cycle(void)
{
    uint32_t timeout = ADC_SAMPLE_TIMEOUT;

    DMA_ClearFlag(DMA1_FLAG_TC1);
    while (DMA_GetFlagStatus(DMA1_FLAG_TC1) == RESET)
    {
        if (--timeout == 0U)
        {
            return ADC_ERROR;
        }
        delay_us(10);
    }
    DMA_ClearFlag(DMA1_FLAG_TC1);
    return ADC_EOK;
}

/**
 * @brief  将 ADC 通道号映射为 DMA 缓冲区列索引
 * @param[in] ADC_Channel ADC 通道号（支持 ADC_Channel_0 / ADC_Channel_1）
 * @retval 0  通道 0（PA0：PH4052）
 * @retval 1  通道 1（PA1：SH393）
 * @retval -1 不支持的通道
 */
static int8_t adc1_channel_to_col(uint8_t ADC_Channel)
{
    if (ADC_Channel == ADC_Channel_0)
        return 0; /* PA0: PH4052 */
    if (ADC_Channel == ADC_Channel_1)
        return 1; /* PA1: SH393  */
    return -1;
}

uint8_t adcx_init(ADC_TypeDef *ADCx)
{
    ADC_InitTypeDef adc;
    DMA_InitTypeDef dma;
    uint32_t timeout;

    /* 1. 参数检查（STM32F103C8T6 仅 ADC1 连接至 DMA1_Channel1） */
    if (ADCx != ADC1)
        return ADC_ERROR;

    /* 若已完成初始化，等待连续两轮 TC1（先结束当前半轮，再完成一整轮 16 样本采样），确保新配置为 AIN 的引脚完全覆盖旧缓存 */
    if (g_adc1_inited)
    {
        if (adc1_wait_dma_cycle() != ADC_EOK)
        {
            return ADC_ERROR;
        }
        return adc1_wait_dma_cycle();
    }

    /* 2. 使能 DMA1 与 ADC1 时钟，配置 ADC 时钟分频（72MHz / 6 = 12MHz） */
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div6);

    /* 3. 配置 DMA1_Channel1：外设 ADC1->DR -> 内存 g_adc1_dma_buf 循环搬运 */
    DMA_DeInit(DMA1_Channel1);
    dma.DMA_PeripheralBaseAddr = (uint32_t)&(ADC1->DR);
    dma.DMA_MemoryBaseAddr = (uint32_t)g_adc1_dma_buf;
    dma.DMA_DIR = DMA_DIR_PeripheralSRC;
    dma.DMA_BufferSize = (uint32_t)(ADC1_DMA_SAMPLE_NUM * ADC1_DMA_CH_NUM);
    dma.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    dma.DMA_MemoryInc = DMA_MemoryInc_Enable;
    dma.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
    dma.DMA_MemoryDataSize = DMA_MemoryDataSize_HalfWord;
    dma.DMA_Mode = DMA_Mode_Circular;
    dma.DMA_Priority = DMA_Priority_Medium;
    dma.DMA_M2M = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel1, &dma);
    DMA_Cmd(DMA1_Channel1, ENABLE);

    /* 4. 配置 ADC1：独立模式 + 双通道扫描 + 连续转换 */
    ADC_DeInit(ADC1);
    adc.ADC_Mode = ADC_Mode_Independent;
    adc.ADC_DataAlign = ADC_DataAlign_Right;
    adc.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
    adc.ADC_ContinuousConvMode = ENABLE;
    adc.ADC_ScanConvMode = ENABLE;
    adc.ADC_NbrOfChannel = ADC1_DMA_CH_NUM;
    ADC_Init(ADC1, &adc);

    /* 5. 配置规则通道扫描顺序（Rank 与缓冲区列号一致，采样周期 239.5） */
    ADC_RegularChannelConfig(ADC1, ADC_Channel_0, 1, ADC_SampleTime_239Cycles5);
    ADC_RegularChannelConfig(ADC1, ADC_Channel_1, 2, ADC_SampleTime_239Cycles5);

    /* 6. 使能 ADC1 DMA 请求与 ADC1 外设，并执行上电校准 */
    ADC_DMACmd(ADC1, ENABLE);
    ADC_Cmd(ADC1, ENABLE);
    delay_us(20); /* 等待 ADC 内部稳定 */

    /* ADC 复位校准 */
    ADC_ResetCalibration(ADC1);
    timeout = ADC_CALIB_TIMEOUT;
    while (ADC_GetResetCalibrationStatus(ADC1) == SET)
    {
        if (--timeout == 0)
        {
            ADC_Cmd(ADC1, DISABLE);
            DMA_Cmd(DMA1_Channel1, DISABLE);
            return ADC_ERROR;
        }
        delay_us(10);
    }

    /* ADC 开始校准 */
    ADC_StartCalibration(ADC1);
    timeout = ADC_CALIB_TIMEOUT;
    while (ADC_GetCalibrationStatus(ADC1) == SET)
    {
        if (--timeout == 0)
        {
            ADC_Cmd(ADC1, DISABLE);
            DMA_Cmd(DMA1_Channel1, DISABLE);
            return ADC_ERROR;
        }
        delay_us(10);
    }

    /* 7. 软件触发一次，此后硬件持续自动扫描并由 DMA 循环更新缓冲区 */
    DMA_ClearFlag(DMA1_FLAG_TC1);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    /* 等待首轮完整 16x2 样本填满（约 672 us），避免 SysTick delay_ms(1) 截断读取未初始化零值 */
    if (adc1_wait_dma_cycle() != ADC_EOK)
    {
        ADC_Cmd(ADC1, DISABLE);
        DMA_Cmd(DMA1_Channel1, DISABLE);
        return ADC_ERROR;
    }

    g_adc1_inited = 1U;
    return ADC_EOK;
}

uint8_t adcx_get_value(ADC_TypeDef *ADCx, uint8_t ADC_Channel, uint8_t ADC_SampleTime, uint16_t *value)
{
    int8_t col = adc1_channel_to_col(ADC_Channel);
    (void)ADC_SampleTime;

    if (ADCx != ADC1 || value == NULL || !g_adc1_inited || col < 0)
        return ADC_ERROR;

    *value = (uint16_t)(g_adc1_dma_buf[0][col] & ADC_MAX_VALUE);
    return ADC_EOK;
}

uint8_t adcx_get_value_filter(ADC_TypeDef *ADCx, uint8_t ADC_Channel, uint8_t ADC_SampleTime, uint8_t n, uint16_t *value)
{
    uint16_t buf[ADC1_DMA_SAMPLE_NUM];
    uint16_t tmp;
    uint8_t round, cmp;
    uint32_t sum = 0U;
    uint8_t valid_cnt;
    int8_t col = adc1_channel_to_col(ADC_Channel);
    (void)ADC_SampleTime;

    if (ADCx != ADC1 || value == NULL || !g_adc1_inited || col < 0)
        return ADC_ERROR;
    if (n > ADC1_DMA_SAMPLE_NUM || n < 4U)
        return ADC_ERROR;

    /* 从 DMA 缓冲区抓取对应通道的 n 个最新 12 位样本 */
    for (round = 0U; round < n; round++)
    {
        buf[round] = (uint16_t)(g_adc1_dma_buf[round][col] & ADC_MAX_VALUE);
    }

    /* 排序 */
    for (round = 0U; round < (uint8_t)(n - 1U); round++)
    {
        for (cmp = (uint8_t)(round + 1U); cmp < n; cmp++)
        {
            if (buf[round] > buf[cmp])
            {
                tmp = buf[round];
                buf[round] = buf[cmp];
                buf[cmp] = tmp;
            }
        }
    }

    /* 去掉一个最大值与一个最小值，中间 n-2 个样本四舍五入取平均 */
    valid_cnt = (uint8_t)(n - 2U);
    for (round = 1U; round < (uint8_t)(n - 1U); round++)
    {
        sum += buf[round];
    }
    *value = (uint16_t)((sum + (uint32_t)(valid_cnt / 2U)) / (uint32_t)valid_cnt);

    return ADC_EOK;
}
