/**
 * @file    encoder.c
 * @brief   EC11 旋转编码器硬件正交解码（TIM 编码器模式）驱动实现
 */
#include "encoder.h"
#include "board_config.h"
#include "stm32f10x.h"

static uint16_t s_last_cnt = 0U; /**< 上次读取的硬件编码器计数器值 */
static int32_t s_raw_accum = 0;  /**< 未满一格定位的残余硬件计数累加器 */
static uint8_t s_inited = 0U;    /**< 编码器初始化完成标志 */

void encoder_init(void)
{
    GPIO_InitTypeDef gpio_init;
    TIM_TimeBaseInitTypeDef tim_base;
    TIM_ICInitTypeDef tim_ic;

    BOARD_ENCODER_GPIO_CLK_ENABLE();
    BOARD_ENCODER_TIM_CLK_ENABLE();

    /* 模块板载 10k 上拉与 10k 串联 RC 滤波，A/B 相采用浮空输入避免与内部上拉分压 */
    gpio_init.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;

    gpio_init.GPIO_Pin = BOARD_ENCODER_A_GPIO_PIN;
    GPIO_Init(BOARD_ENCODER_A_GPIO_PORT, &gpio_init);

    gpio_init.GPIO_Pin = BOARD_ENCODER_B_GPIO_PIN;
    GPIO_Init(BOARD_ENCODER_B_GPIO_PORT, &gpio_init);

    TIM_DeInit(BOARD_ENCODER_TIM_INTERFACE);

    TIM_TimeBaseStructInit(&tim_base);
    tim_base.TIM_Prescaler = 0U;
    tim_base.TIM_CounterMode = TIM_CounterMode_Up;
    tim_base.TIM_Period = 0xFFFFU;
    tim_base.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(BOARD_ENCODER_TIM_INTERFACE, &tim_base);

    /* 先配置 CH1/CH2 最大硬件数字滤波（0x0F），再启用正交编码器模式避免配置覆盖 */
    TIM_ICStructInit(&tim_ic);
    tim_ic.TIM_Channel = TIM_Channel_1;
    tim_ic.TIM_ICFilter = 0x0FU;
    TIM_ICInit(BOARD_ENCODER_TIM_INTERFACE, &tim_ic);

    tim_ic.TIM_Channel = TIM_Channel_2;
    tim_ic.TIM_ICFilter = 0x0FU;
    TIM_ICInit(BOARD_ENCODER_TIM_INTERFACE, &tim_ic);

    TIM_EncoderInterfaceConfig(BOARD_ENCODER_TIM_INTERFACE,
                               TIM_EncoderMode_TI12,
                               TIM_ICPolarity_Rising,
                               TIM_ICPolarity_Rising);

    TIM_SetCounter(BOARD_ENCODER_TIM_INTERFACE, 0U);
    TIM_Cmd(BOARD_ENCODER_TIM_INTERFACE, ENABLE);

    s_last_cnt = 0U;
    s_raw_accum = 0;
    s_inited = 1U;
}

int16_t encoder_poll_steps(void)
{
    uint16_t curr_cnt;
    int16_t delta;
    int32_t steps = 0;

    if (s_inited == 0U)
    {
        return 0;
    }

    curr_cnt = TIM_GetCounter(BOARD_ENCODER_TIM_INTERFACE);
    delta = (int16_t)(curr_cnt - s_last_cnt);
    s_last_cnt = curr_cnt;

    if (delta != 0)
    {
        s_raw_accum += (int32_t)delta;
        steps = s_raw_accum / (int32_t)BOARD_ENCODER_COUNTS_PER_DETENT;
        if (steps != 0)
        {
            s_raw_accum -= steps * (int32_t)BOARD_ENCODER_COUNTS_PER_DETENT;
        }
    }

    return (int16_t)steps;
}
