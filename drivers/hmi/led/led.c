/**
 * @file    led.c
 * @brief   板载 LED 驱动实现
 */
#include "led.h"

void led_init(void)
{
    GPIO_InitTypeDef gpio;

    LED_GPIO_CLK_ENABLE();

    gpio.GPIO_Pin = LED_GPIO_PIN;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    /* 先设置关闭电平，再启用输出，避免初始化时短暂点亮 */
    GPIO_WriteBit(LED_GPIO_PORT, LED_GPIO_PIN, Bit_SET);
    GPIO_Init(LED_GPIO_PORT, &gpio);
}

void led0_toggle(void)
{
    while (1)
    {
        GPIO_WriteBit(LED_GPIO_PORT, LED_GPIO_PIN, Bit_RESET);
        delay_ms(200);
        GPIO_WriteBit(LED_GPIO_PORT, LED_GPIO_PIN, Bit_SET);
        delay_ms(200);
    }
}

void led_set(uint8_t on)
{
    GPIO_WriteBit(LED_GPIO_PORT, LED_GPIO_PIN, on ? Bit_RESET : Bit_SET);
}
