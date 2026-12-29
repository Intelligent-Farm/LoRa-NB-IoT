/**
 * @file    main_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）主程序入口
 */
#include "app_config.h"
#include "buzzer.h"
#include "control_gateway.h"
#include "delay.h"
#include "display_gateway.h"
#include "edge_automation.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"
#include "stm32f10x.h"
#include "storage.h"
#include "system_init.h"
#include "transmission.h"

#if !defined(DEVICE_GATEWAY) || defined(DEVICE_NODE) || defined(DEVICE_ACTUATOR)
#error "main_gateway.c must only be compiled for the gateway (DEVICE_GATEWAY) target"
#endif

/**
 * @brief  网关端（DEVICE_GATEWAY）主程序入口
 * @return 永不返回（嵌入式常驻主循环）
 */
int main(void)
{
    sensor_data_t display_data = {0};
    comm_status_t comm_status = {0};
    control_ack_t control_ack = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF, 0U};

    system_common_init();

    /* 初始化通信、外部离线存储与断网边缘联动引擎 */
    transmission_lora_init();
    iwdg_feed();
    (void)storage_init();
    (void)edge_automation_init(storage_get_flash_ops(), APP_EDGE_RULES_FLASH_ADDR);
    iwdg_feed();
    transmission_nbiot_init();
    iwdg_feed();

    /* 开机联网成功后立即同步一次本地软件 RTC 锚点，确保后续断网期间离线时间戳准确 */
    (void)storage_sync_time(g_nb_mqtt_connected);

    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
    iwdg_feed();

    /* 清空 NB-IoT 入网期间 LoRa 串口累积的旧帧/半帧，避免进入主循环首拍误报 Parse Error */
    transmission_lora_flush_rx();

    while (1)
    {
        uint8_t key_val = key_pop_event();
        uint8_t nb_maint;
        uint8_t lora_recv_status;

        /* 0. 主循环喂狗 */
        iwdg_feed();

        /* 1. 先处理控制指令转发与待上报 ACK，再执行可能等待 AT 应答的状态查询 */
        if (control_gateway_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        /* 2. NB-IoT 掉线或连续发送失败时，按节流周期自动重连 */
        nb_maint = transmission_nbiot_maintain();
        if (nb_maint == TRANS_OK || nb_maint == TRANS_ERROR)
        {
            display_force_refresh();
        }

        /* 3. 获取底层通信与离线缓存状态（含节流 CSQ） */
        comm_status = get_comm_status();

        /* 4. 统一接收 LoRa 上行帧（自动区分传感器数据帧与控制执行 ACK 回执帧） */
        lora_recv_status = transmission_lora_receive_uplink(&display_data, &control_ack);

        if (lora_recv_status == TRANS_RECV_OK)
        {
            uint8_t nbiot_send_status;
            control_cmd_t edge_cmds[5];
            uint8_t edge_cnt;
            uint8_t idx;

            display_gateway_update(&display_data, &comm_status, key_val);
            buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_FAST, 200);

            storage_stamp_timestamp(&display_data, comm_status.nbiot_connected);

            nbiot_send_status = transmission_nbiot_send(&display_data);
            if (nbiot_send_status != TRANS_OK)
            {
                /* 在线发布失败或处于断网态时，自动落盘至 W25Q64 待复网后补传 */
                if (storage_cache_push(&display_data) == STORAGE_OK)
                {
                    comm_status = get_comm_status();
                    display_force_refresh();
                    display_gateway_update(&display_data, &comm_status, 0U);
                }
                else
                {
                    display_error("NB Send Fail");
                }
            }

            /* NB-IoT 离线且云端模式为自动时，由网关边缘引擎接管本地回差联动 */
            edge_cnt = edge_automation_evaluate(&display_data, g_nb_mqtt_connected,
                                                get_ms(), edge_cmds, 5U);
            for (idx = 0U; idx < edge_cnt; idx++)
            {
                if (!control_gateway_enqueue_edge_cmd(&edge_cmds[idx]))
                {
                    edge_automation_invalidate_device_state(edge_cmds[idx].device);
                }
            }
        }
        else if (lora_recv_status == TRANS_RECV_ACK)
        {
            /* 收到远端控制执行回执 ACK，立即优先通过 NB-IoT 回传云端，再触发蜂鸣与 OLED 刷新 */
            control_gateway_enqueue_ack(&control_ack);
            if (control_gateway_poll() == TRANS_ERROR)
            {
                display_error("Control error");
            }
            buzzer_beep_scene(BUZZER_SCENE_CLICK, BUZZER_MODE_CONTINUOUS, BUZZER_RHYTHM_NONE, 80);
            display_gateway_update(&display_data, &comm_status, key_val);
        }
        else if (lora_recv_status == TRANS_RECV_PARSE_ERROR)
        {
            display_error("Parse Error");
        }
        else
        {
            /* 线路空闲且 NB-IoT 在线时，按节流周期逐条补传 W25Q64 历史离线记录 */
            if (storage_flush_poll(comm_status.nbiot_connected) == STORAGE_OK)
            {
                comm_status = get_comm_status();
                display_force_refresh();
            }
            display_gateway_update(&display_data, &comm_status, key_val);
        }

        /* 5. 处理查询/上传期间缓存的指令与刚入队的控制回执 ACK */
        if (control_gateway_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        __WFI();
    }
}
