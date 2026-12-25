/**
 * @file    delay.c
 * @brief   基于 SysTick 的毫秒/微秒延时与全局时基实现
 */
#include "delay.h"

__IO uint32_t ulTicks; // 全局毫秒计数器

static uint8_t delay_initialized_flag = 0; // 延迟函数初始化标志
static float us_per_mini_tick;             // 每毫秒对应的微秒数

/**
 * @brief       初始化 SysTick 为 1ms 滴答中断（使用 CMSIS 库函数）
 * @retval      无
 */
void systick_init(void)
{
    if (!delay_initialized_flag)
    {
        RCC_ClocksTypeDef clockinfo = {0};
        uint32_t ticks;

        delay_initialized_flag = 1;
        ulTicks = 0;

        /* 获取系统主频 HCLK (72MHz)，计算 1ms 对应的时钟节拍数 (72000) */
        RCC_GetClocksFreq(&clockinfo);
        ticks = clockinfo.HCLK_Frequency / 1000U;

        /* 调用 CMSIS 官方库函数：自动配置 LOAD=ticks-1、清零 VAL、选 HCLK、开中断并启动 */
        SysTick_Config(ticks);
        NVIC_SetPriority(SysTick_IRQn, 0);

        us_per_mini_tick = 1000.0f / (float)ticks;
    }
}

/**
 * @brief       毫秒级延迟
 * @param       Delay: 延迟时长，以毫秒为单位(千分之一秒)
 * @retval      无
 * @note        不允许在中断响应函数中调用此方法
 */
void delay_ms(uint32_t Delay)
{
    systick_init();

    uint32_t start = ulTicks;
    while ((uint32_t)(ulTicks - start) < Delay)
    {
    }
}

/**
 * @brief       获取当前时间，以毫秒（千分之一秒）为单位
 * @retval      当前时间，单位为毫秒（千分之一秒）
 */
uint32_t get_ms(void)
{
    systick_init();

    return ulTicks;
}

/**
 * @brief       获取当前的微秒级时间
 * @retval      当前的微秒级时间
 */
uint64_t get_us(void)
{
    systick_init();

    uint64_t tick;
    uint32_t mini_tick;

    SysTick->CTRL &= ~SysTick_CTRL_COUNTFLAG; // 清除COUNTFLAG

    tick = ulTicks;           // 读取毫秒值
    mini_tick = SysTick->VAL; // 读取SYSTICK的值

    // 直到无溢出标志
    // 读取COUNTERFLAG也会清除它的值
    while (SysTick->CTRL & SysTick_CTRL_COUNTFLAG)
    {
        mini_tick = SysTick->VAL;
        tick = ulTicks;
    }

    // 换算成微秒
    tick *= 1000;                                                       // 毫秒部分乘以1000
    tick += (uint32_t)((SysTick->LOAD - mini_tick) * us_per_mini_tick); // 小数部分折算成微秒

    return tick;
}

/**
 * @brief       微秒级延迟
 * @param       us: 要延迟的时间，单位是微秒
 */
void delay_us(uint32_t us)
{
    systick_init();

    uint64_t expiredTime = get_us() + us + 1;

    while (get_us() < expiredTime)
        ;
}
