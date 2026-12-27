/**
 * @file    main_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）主程序入口
 * @note    LoRa 在线时轮询网关下行控制指令并回传 ACK；未接入 LoRa 时保持全部输出
 *          安全关闭（Fail-Safe）并继续正常运行与喂狗。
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
    uint8_t lora_online = 0U;

    system_common_init();
    control_actuator_init();
    iwdg_feed();

    /* 探测并配置 LoRa；未接入模块时保持全部执行器安全关闭并继续运行 */
    if (transmission_lora_init() == TRANS_OK)
    {
        lora_online = 1U;
        buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
        iwdg_feed();
        transmission_lora_flush_rx();
    }

    while (1)
    {
        uint8_t key_val = key_pop_event();

        iwdg_feed();

        if (lora_online)
        {
            if (control_actuator_poll() == TRANS_ERROR)
            {
                display_error("Control error");
            }
        }

        control_actuator_get_status(&act_status);
        act_status.lora_ready = lora_online ? transmission_lora_is_ready() : 0U;
        display_actuator_update(&act_status, key_val);
        __WFI();
    }
}
