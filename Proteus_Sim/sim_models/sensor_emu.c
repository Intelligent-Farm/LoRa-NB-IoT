/**
 * @file    sensor_emu.c
 * @brief   Proteus 8 虚拟传感器协议仿真器（BH1750 + SHT30 + JW01 CO2）
 * @note    运行于 8MHz HSI 内部时钟，极低仿真 CPU 占用：
 *          - I2C1 从机 (PB6/PB7, 7位地址 0x23) -> 模拟 BH1750 光照传感器
 *          - I2C2 从机 (PB10/PB11, 7位地址 0x44) -> 模拟 SHT30 温湿度传感器（含真 CRC-8）
 *          - USART2 TX (PA2, 9600 8N1) -> 周期发送 JW01 CO2 6 字节校验帧
 *          - ADC1 采样 4 路交互电位器 (0~3.3V):
 *              PA0 -> 空气温度 (-10.0 ~ +60.0 C)
 *              PA1 -> 空气湿度 (0.0 ~ 100.0 %RH)
 *              PA4 -> 光照强度 (0.0 ~ 2000.0 lux)
 *              PA5 -> CO2 浓度 (400 ~ 2400 ppm)
 */
#include "stm32f10x.h"
#include <stdint.h>

/* 供外设库查询的系统主频（8MHz HSI，无需外部晶振与 PLL） */
uint32_t SystemCoreClock = 32000000U;

void SystemInit(void)
{
    RCC->CR |= (uint32_t)0x00000001U; /* HSION */
    RCC->CFGR &= (uint32_t)0xF0FF0000U;
    RCC->CR &= (uint32_t)0xFEF6FFFFU;
    RCC->CR &= (uint32_t)0xFFFBFFFFU;
    RCC->CFGR &= (uint32_t)0xFF80FFFFU;
    RCC->CIR = 0x009F0000U;

    /* HSI/2 (4MHz) * 8 = 32MHz，保障 I2C1/I2C2 从机快速应答 */
    FLASH->ACR |= FLASH_ACR_PRFTBE;
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_1;
    RCC->CFGR |= RCC_CFGR_PLLMULL8;
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0U) {}
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}

    SCB->VTOR = FLASH_BASE;
    SystemCoreClock = 32000000U;
}

/* ── 全局 1ms 时基 ── */
static volatile uint32_t g_ms = 0;

void SysTick_Handler(void)
{
    g_ms++;
}

/* ── 传感器数据缓存（供 I2C 中断实时读取） ── */
static volatile uint8_t g_bh_buf[2]  = { 0x02, 0x58 }; /* 默认 600 -> 500.0 lux */
static volatile uint8_t g_bh_tx_idx  = 0;

static volatile uint8_t g_sht_buf[6] = { 0x66, 0x66, 0x00, 0x99, 0x99, 0x00 }; /* 默认 25C, 60% */
static volatile uint8_t g_sht_tx_idx = 0;

static volatile uint16_t g_co2_ppm   = 800;

static uint8_t sht30_crc8(uint8_t b0, uint8_t b1)
{
    uint8_t data[2] = { b0, b1 };
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < 2; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
        {
            crc = (crc & 0x80U) ? (uint8_t)((crc << 1) ^ 0x31U) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static void update_buffers_from_adc(uint16_t adc_temp, uint16_t adc_humi,
                                    uint16_t adc_light, uint16_t adc_co2)
{
    /* 温度: -10.0 ~ +60.0 C -> T_raw = (T + 45) * 65535 / 175 */
    float temp_c = -10.0f + ((float)adc_temp / 4095.0f) * 70.0f;
    uint16_t t_raw = (uint16_t)(((temp_c + 45.0f) * 65535.0f) / 175.0f);

    /* 湿度: 0.0 ~ 100.0 %RH -> H_raw = RH * 65535 / 100 */
    float humi_pct = ((float)adc_humi / 4095.0f) * 100.0f;
    uint16_t h_raw = (uint16_t)((humi_pct * 65535.0f) / 100.0f);

    /* 光照: 0 ~ 2000 lux -> raw = lux * 1.2 */
    float lux = ((float)adc_light / 4095.0f) * 2000.0f;
    uint16_t l_raw = (uint16_t)(lux * 1.2f);

    /* CO2: 400 ~ 2400 ppm */
    uint16_t co2 = (uint16_t)(400U + ((uint32_t)adc_co2 * 2000U) / 4095U);

    uint8_t t_hi = (uint8_t)(t_raw >> 8);
    uint8_t t_lo = (uint8_t)(t_raw & 0xFFU);
    uint8_t t_crc = sht30_crc8(t_hi, t_lo);
    uint8_t h_hi = (uint8_t)(h_raw >> 8);
    uint8_t h_lo = (uint8_t)(h_raw & 0xFFU);
    uint8_t h_crc = sht30_crc8(h_hi, h_lo);

    __disable_irq();
    g_sht_buf[0] = t_hi;
    g_sht_buf[1] = t_lo;
    g_sht_buf[2] = t_crc;
    g_sht_buf[3] = h_hi;
    g_sht_buf[4] = h_lo;
    g_sht_buf[5] = h_crc;

    g_bh_buf[0] = (uint8_t)(l_raw >> 8);
    g_bh_buf[1] = (uint8_t)(l_raw & 0xFFU);

    g_co2_ppm = co2;
    __enable_irq();
}

/* ── 轮询式 I2C 从机服务（预装 tx_buf[0] 消除 Proteus NOSTRETCH 首字节移位） ── */
static void i2c_slave_service(I2C_TypeDef *I2Cx, const volatile uint8_t *tx_buf,
                              uint8_t tx_len, uint8_t *tx_idx, uint8_t *is_tx)
{
    uint32_t sr1 = I2Cx->SR1;

    if (sr1 & (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR))
    {
        I2Cx->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR);
        *is_tx = 0;
        *tx_idx = 0;
        I2Cx->DR = tx_buf[0]; /* 预装下一帧首字节 */
        return;
    }

    if (sr1 & I2C_SR1_STOPF)
    {
        I2Cx->CR1 &= ~I2C_CR1_PE;
        I2Cx->CR1 |= (I2C_CR1_PE | I2C_CR1_ACK);
        *is_tx = 0;
        *tx_idx = 0;
        I2Cx->DR = tx_buf[0]; /* 写命令 STOP 后立刻预装读响应首字节 */
        return;
    }

    if (sr1 & I2C_SR1_ADDR)
    {
        uint32_t sr2 = I2Cx->SR2;
        if (sr2 & I2C_SR2_TRA)
        {
            /* NOSTRETCH 下硬件已将预装的 tx_buf[0] 送入移位器作为第 0 字节，
               此处直接装载 tx_buf[1] 作为第 1 字节 */
            *is_tx = 1;
            *tx_idx = 1;
            if (tx_len > 1U)
            {
                I2Cx->DR = tx_buf[(*tx_idx)++];
            }
            else
            {
                I2Cx->DR = tx_buf[0];
            }
        }
        else
        {
            *is_tx = 0;
        }
        return;
    }

    if (!(*is_tx) && (sr1 & I2C_SR1_RXNE))
    {
        volatile uint8_t cmd = (uint8_t)I2Cx->DR;
        (void)cmd;
    }

    if ((*is_tx) && (sr1 & I2C_SR1_TXE))
    {
        if (*tx_idx < tx_len)
        {
            I2Cx->DR = tx_buf[(*tx_idx)++];
        }
        else
        {
            I2Cx->DR = tx_buf[0]; /* 帧末预装下一帧首字节 */
        }
    }
}

/* ── 硬件初始化 ── */
static void adc_init_emu(void)
{
    GPIO_InitTypeDef gpio;
    ADC_InitTypeDef adc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div2);

    gpio.GPIO_Pin  = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_4 | GPIO_Pin_5;
    gpio.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(GPIOA, &gpio);

    ADC_StructInit(&adc);
    adc.ADC_Mode               = ADC_Mode_Independent;
    adc.ADC_ScanConvMode       = DISABLE;
    adc.ADC_ContinuousConvMode = DISABLE;
    adc.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign          = ADC_DataAlign_Right;
    adc.ADC_NbrOfChannel       = 1;
    ADC_Init(ADC1, &adc);
    ADC_Cmd(ADC1, ENABLE);

    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1) == SET) {}
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1) == SET) {}
}

static uint16_t adc_read_ch(uint8_t ch)
{
    ADC_RegularChannelConfig(ADC1, ch, 1, ADC_SampleTime_55Cycles5);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET) {}
    return ADC_GetConversionValue(ADC1);
}

static void i2c_slave_init(I2C_TypeDef *I2Cx, uint16_t own_addr_8bit,
                           IRQn_Type ev_irq, IRQn_Type er_irq)
{
    GPIO_InitTypeDef gpio;
    I2C_InitTypeDef i2c;
    NVIC_InitTypeDef nvic;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    if (I2Cx == I2C1)
    {
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);
        gpio.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7;
    }
    else
    {
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C2, ENABLE);
        gpio.GPIO_Pin = GPIO_Pin_10 | GPIO_Pin_11;
    }
    gpio.GPIO_Mode  = GPIO_Mode_AF_OD;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    I2C_DeInit(I2Cx);
    I2C_StructInit(&i2c);
    i2c.I2C_Mode                = I2C_Mode_I2C;
    i2c.I2C_DutyCycle           = I2C_DutyCycle_2;
    i2c.I2C_OwnAddress1         = own_addr_8bit;
    i2c.I2C_Ack                 = I2C_Ack_Enable;
    i2c.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    i2c.I2C_ClockSpeed          = 100000;
    I2C_Init(I2Cx, &i2c);
    I2Cx->CR1 |= I2C_CR1_NOSTRETCH;
    I2C_Cmd(I2Cx, ENABLE);
    (void)ev_irq;
    (void)er_irq;
    (void)nvic;
}

static void jw01_uart_init_emu(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_2; /* USART2_TX -> 接节点 USART2_RX (PA3) */
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    USART_StructInit(&usart);
    usart.USART_BaudRate = 9600;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_Mode = USART_Mode_Tx;
    USART_Init(USART2, &usart);
    USART_Cmd(USART2, ENABLE);
}

static void jw01_send_frame(uint16_t ppm)
{
    uint8_t frame[6];
    frame[0] = 0x2CU;
    frame[1] = (uint8_t)(ppm >> 8);
    frame[2] = (uint8_t)(ppm & 0xFFU);
    frame[3] = 0x00U;
    frame[4] = 0x00U;
    frame[5] = (uint8_t)(frame[0] + frame[1] + frame[2] + frame[3] + frame[4]);

    for (uint8_t i = 0; i < 6U; i++)
    {
        while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET) {}
        USART_SendData(USART2, frame[i]);
    }
}

int main(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    SysTick_Config(SystemCoreClock / 1000U); /* 1ms tick */

    adc_init_emu();
    update_buffers_from_adc(2048, 2457, 1024, 819); /* 初始默认：25C, 60%, 500 lux, 800 ppm */

    /* BH1750: 7位地址 0x23 -> 8位 0x46; SHT30: 7位地址 0x44 -> 8位 0x88 */
    i2c_slave_init(I2C1, 0x46U, I2C1_EV_IRQn, I2C1_ER_IRQn);
    i2c_slave_init(I2C2, 0x88U, I2C2_EV_IRQn, I2C2_ER_IRQn);
    I2C1->DR = g_bh_buf[0];
    I2C2->DR = g_sht_buf[0];
    jw01_uart_init_emu();

    uint32_t last_adc_ms = 0;
    uint32_t last_jw01_ms = 0;
    uint8_t bh_idx = 0, bh_tx = 0;
    uint8_t sht_idx = 0, sht_tx = 0;

    while (1)
    {
        i2c_slave_service(I2C1, g_bh_buf, 2U, &bh_idx, &bh_tx);
        i2c_slave_service(I2C2, g_sht_buf, 6U, &sht_idx, &sht_tx);

        uint32_t now = g_ms;
        if (now - last_adc_ms >= 250U)
        {
            last_adc_ms = now;
            uint16_t a_t = adc_read_ch(ADC_Channel_0);
            uint16_t a_h = adc_read_ch(ADC_Channel_1);
            uint16_t a_l = adc_read_ch(ADC_Channel_4);
            uint16_t a_c = adc_read_ch(ADC_Channel_5);
            update_buffers_from_adc(a_t, a_h, a_l, a_c);
            if (!bh_tx)
            {
                I2C1->DR = g_bh_buf[0];
            }
            if (!sht_tx)
            {
                I2C2->DR = g_sht_buf[0];
            }
        }

        if (now - last_jw01_ms >= 150U)
        {
            last_jw01_ms = now;
            jw01_send_frame(g_co2_ppm);
        }
    }
}
