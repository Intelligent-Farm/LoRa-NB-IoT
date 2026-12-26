/**
 * @file    main_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）主程序入口骨架
 */
#include "buzzer.h"
#include "control_actuator.h"
#include "display_actuator.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "stm32f10x.h"
#include "system_init.h"

#if !defined(DEVICE_ACTUATOR) || defined(DEVICE_NODE) || defined(DEVICE_GATEWAY)
#error "main_actuator.c must only be compiled for the actuator (DEVICE_ACTUATOR) target"
#endif

/**
 * @brief  执行器节点（DEVICE_ACTUATOR）主程序入口
 * @return 永不返回（嵌入式常驻主循环）
 */
int main(void)
{
    actuator_display_status_t act_status = {0};

    system_common_init();

    transmission_lora_init();
    iwdg_feed();
    control_actuator_init();
    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
    iwdg_feed();

    transmission_lora_flush_rx();

    while (1)
    {
        uint8_t key_val = key_pop_event();

        iwdg_feed();

        if (control_actuator_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        act_status.lora_ready = transmission_lora_is_ready();
        display_actuator_update(&act_status, key_val);
        __WFI();
    }
}
