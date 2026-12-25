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
#include "key.h"
#include "lora_transmission.h"
#include "stm32f10x.h"
#include "system_init.h"

#if !defined(DEVICE_NODE) || defined(DEVICE_GATEWAY) || defined(DEVICE_ACTUATOR)
#error "main_node.c must only be compiled for the node (DEVICE_NODE) target"
#endif

int main(void)
{
    system_common_init();

    /* ─── 初始化硬件与通信 ─── */
    transmission_lora_init(); /* 发送端仅初始化 LoRa 模块 */
    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);

    acquisition_init(); /* 初始化传感器采集外设 */

    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);

    /* ─── 运行状态变量 ─── */
    sensor_data_t local_data = {0};
    node_display_status_t node_status = {0};

    /* 调度器时间锚点（单位：毫秒，周期集中配置于 app_config.h） */
    uint32_t last_collect_ms = 0;
    uint32_t last_send_ms = 0;
    const uint32_t COLLECT_INTERVAL_MS = APP_NODE_COLLECT_INTERVAL_MS;
    const uint32_t SEND_INTERVAL_MS = APP_NODE_SEND_INTERVAL_MS;

    /* 清空启动/传感器初始化期间串口残留的 AT 应答或半帧，避免开机误报 Control error */
    transmission_lora_flush_rx();

    while (1)
    {
        /* 1. 获取系统运行时间并取出 1ms 中断锁存的按键事件 */
        uint32_t sys_uptime_ms = get_ms();
        uint8_t key_val = key_pop_event();

        /* 优先处理下行；仅在节点操作 PC13，网关 PC13 已用于 NB-IoT 供电。 */
        if (control_node_poll() == TRANS_ERROR)
            display_error("Control error");

        /* 2. 定时采集传感器数据 */
        if (sys_uptime_ms - last_collect_ms >= COLLECT_INTERVAL_MS)
        {
            last_collect_ms = sys_uptime_ms;
            if (acquisition_poll() == ACQ_OK)
            {
                acquisition_read(&local_data);
                local_data.data_valid = 1;
                /* 架构注意：发送端不具备联网能力，无需关心真实时间戳。
                 * 这里的 local_data.timestamp 保持默认的 0 即可。
                 * 真实时间会在数据抵达接收端网关时，由网关向基站索取并统一打标。
                 */
            }
            else
            {
                local_data.data_valid = 0;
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

        /* 4. 更新采集端专属 OLED UI 显示（不含 NB-IoT 信息） */
        node_status.lora_ready = transmission_lora_is_ready();
        node_status.sensor_valid = local_data.data_valid;
        display_node_update(&local_data, &node_status, key_val);

        /* 休眠等待硬件中断唤醒，极大降低传感器节点功耗 */
        __WFI();
    }
}
