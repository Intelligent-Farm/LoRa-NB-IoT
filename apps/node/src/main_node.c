/**
 * @file    main_node.c
 * @brief   采集节点（DEVICE_NODE）主程序入口
 */
#include "acquisition.h"
#include "app_config.h"
#include "buzzer.h"
#include "control_node.h"
#include "delay.h"
#include "display_node.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "stm32f10x.h"
#include "system_init.h"

#if !defined(DEVICE_NODE) || defined(DEVICE_GATEWAY) || defined(DEVICE_ACTUATOR)
#error "main_node.c must only be compiled for the node (DEVICE_NODE) target"
#endif

/**
 * @brief  采集节点（DEVICE_NODE）主程序入口
 * @return 永不返回（嵌入式常驻主循环）
 */
int main(void)
{
    sensor_data_t local_data = {0};
    node_display_status_t node_status = {0};
    uint32_t last_collect_ms = 0U;
    uint32_t last_send_ms = 0U;
    const uint32_t COLLECT_INTERVAL_MS = APP_NODE_COLLECT_INTERVAL_MS;
    const uint32_t SEND_INTERVAL_MS = APP_NODE_SEND_INTERVAL_MS;

    system_common_init();

    /* 初始化硬件与通信 */
    transmission_lora_init();
    iwdg_feed();
    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
    iwdg_feed();

    acquisition_init();
    iwdg_feed();
    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
    iwdg_feed();

    /* 清空启动/传感器初始化期间串口残留的 AT 应答或半帧，避免开机误报 Control error */
    transmission_lora_flush_rx();

    while (1)
    {
        uint32_t sys_uptime_ms = get_ms();
        uint8_t key_val = key_pop_event();

        /* 0. 主循环喂狗 */
        iwdg_feed();

        /* 1. 优先处理下行控制指令并回传 ACK；仅采集端操作 PC13 LED */
        if (control_node_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        /* 2. 定时采集传感器数据（单路容错：全成功或部分成功均保持有效上报） */
        if (sys_uptime_ms - last_collect_ms >= COLLECT_INTERVAL_MS)
        {
            uint8_t acq_ret;
            last_collect_ms = sys_uptime_ms;
            acq_ret = acquisition_poll();
            if (acq_ret == ACQ_OK || acq_ret == ACQ_PARTIAL)
            {
                acquisition_read(&local_data);
                local_data.data_valid = 1U;
            }
            else
            {
                local_data.data_valid = 0U;
            }
        }

        /* 3. 定时通过 LoRa 发射数据 */
        if (sys_uptime_ms - last_send_ms >= SEND_INTERVAL_MS)
        {
            last_send_ms = sys_uptime_ms;

            if (local_data.data_valid)
            {
                uint8_t lora_send_status = transmission_lora_send(&local_data);

                if (lora_send_status == TRANS_OK)
                {
                    node_status.tx_count++;
                    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_FAST, 200);
                }
                else if (lora_send_status == TRANS_TRUNCATED)
                {
                    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_ALARM, 200);
                }
            }
        }

        /* 4. 更新采集端专属 OLED UI 显示（展示健康传感器路数，不含 NB-IoT 信息） */
        node_status.lora_ready = transmission_lora_is_ready();
        node_status.sensor_valid = local_data.data_valid;
        node_status.sensor_healthy_cnt = acquisition_get_healthy_count();
        display_node_update(&local_data, &node_status, key_val);

        /* 休眠等待 SysTick 1ms / 串口等硬件中断唤醒 */
        __WFI();
    }
}
