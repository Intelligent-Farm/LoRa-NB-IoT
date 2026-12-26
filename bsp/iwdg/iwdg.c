/**
 * @file    iwdg.c
 * @brief   STM32F10x 独立看门狗（IWDG）BSP 驱动实现
 */
#include "iwdg.h"
#include "stm32f10x.h"
#include "stm32f10x_iwdg.h"
#include "stm32f10x_rcc.h"

/* STM32F103 内部 LSI 典型频率为 40kHz，256 分频后步进约 6.4ms，满量程约 26.2s */
#define IWDG_LSI_FREQ_HZ 40000UL
#define IWDG_PRESCALER_DIV 256UL
#define IWDG_MIN_TIMEOUT_MS 100U
#define IWDG_MAX_TIMEOUT_MS 26000U
#define IWDG_MAX_RELOAD 0x0FFFU
#define IWDG_REG_WAIT_GUARD 100000U

static uint8_t s_reset_by_iwdg = 0U;

/**
 * @brief  带有限计数的 IWDG 寄存器更新标志清除等待
 * @param[in] flag 待等待清零的 IWDG 状态标志（IWDG_FLAG_PVU / IWDG_FLAG_RVU）
 */
static void iwdg_wait_flag_reset(uint16_t flag)
{
    uint32_t guard = IWDG_REG_WAIT_GUARD;

    while (IWDG_GetFlagStatus(flag) != RESET && guard > 0U)
    {
        guard--;
    }
}

void iwdg_init(uint32_t timeout_ms)
{
    uint32_t reload;

    if (RCC_GetFlagStatus(RCC_FLAG_IWDGRST) != RESET)
    {
        s_reset_by_iwdg = 1U;
    }
    else
    {
        s_reset_by_iwdg = 0U;
    }
    RCC_ClearFlag();

    if (timeout_ms < IWDG_MIN_TIMEOUT_MS)
    {
        timeout_ms = IWDG_MIN_TIMEOUT_MS;
    }
    else if (timeout_ms > IWDG_MAX_TIMEOUT_MS)
    {
        timeout_ms = IWDG_MAX_TIMEOUT_MS;
    }

    reload = (timeout_ms * (IWDG_LSI_FREQ_HZ / 1000UL)) / IWDG_PRESCALER_DIV;
    if (reload == 0UL)
    {
        reload = 1UL;
    }
    else if (reload > IWDG_MAX_RELOAD)
    {
        reload = IWDG_MAX_RELOAD;
    }

    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    iwdg_wait_flag_reset(IWDG_FLAG_PVU);
    IWDG_SetPrescaler(IWDG_Prescaler_256);

    iwdg_wait_flag_reset(IWDG_FLAG_RVU);
    IWDG_SetReload((uint16_t)reload);

    IWDG_ReloadCounter();
    IWDG_Enable();
}

void iwdg_feed(void)
{
    IWDG_ReloadCounter();
}

uint8_t iwdg_was_reset_by_watchdog(void)
{
    return s_reset_by_iwdg;
}
