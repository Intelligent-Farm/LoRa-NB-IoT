/**
 * @file    main_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）主程序入口骨架
 */
#include "stm32f10x.h"
#include "system_init.h"
#include "buzzer.h"
#include "display.h"
#include "lora_transmission.h"
#include "control_actuator.h"

#if !defined(DEVICE_ACTUATOR) || defined(DEVICE_NODE) || defined(DEVICE_GATEWAY)
#error "main_actuator.c must only be compiled for the actuator (DEVICE_ACTUATOR) target"
#endif

int main(void)
{
    system_common_init();

    transmission_lora_init();
    control_actuator_init();
    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);

    transmission_lora_flush_rx();

    while (1)
    {
        if (control_actuator_poll() == TRANS_ERROR)
            display_error("Control error");

        /* TODO(Step 2): 补充执行器状态 OLED 显示与可选 ACK 回传 */
        __WFI();
    }
}
