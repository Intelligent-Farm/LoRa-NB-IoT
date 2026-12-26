/**
 * @file    main_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）主程序入口
 */
#include "buzzer.h"
#include "control_gateway.h"
#include "display_gateway.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"
#include "stm32f10x.h"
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

    /* 初始化通信模块 */
    transmission_lora_init();
    iwdg_feed();
    transmission_nbiot_init();
    iwdg_feed();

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

        /* 3. 获取底层通信状态（含节流 CSQ） */
        comm_status = get_comm_status();

        /* 4. 统一接收 LoRa 上行帧（自动区分传感器数据帧与控制执行 ACK 回执帧） */
        lora_recv_status = transmission_lora_receive_uplink(&display_data, &control_ack);

        if (lora_recv_status == TRANS_RECV_OK)
        {
            uint32_t unix_timestamp = 0U;
            uint8_t nbiot_send_status;

            display_gateway_update(&display_data, &comm_status, key_val);
            buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_FAST, 200);

            if (nbiot_get_timestamp(&unix_timestamp) == NBIOT_EOK)
            {
                display_data.timestamp = unix_timestamp;
            }

            nbiot_send_status = transmission_nbiot_send(&display_data);
            if (nbiot_send_status != TRANS_OK)
            {
                display_error("NB Send Fail");
            }
        }
        else if (lora_recv_status == TRANS_RECV_ACK)
        {
            /* 收到远端控制执行回执 ACK，入队并通过 NB-IoT 回传至云端 farm/control/ack */
            control_gateway_enqueue_ack(&control_ack);
            buzzer_beep_scene(BUZZER_SCENE_CLICK, BUZZER_MODE_CONTINUOUS, BUZZER_RHYTHM_NONE, 80);
            display_gateway_update(&display_data, &comm_status, key_val);
        }
        else if (lora_recv_status == TRANS_RECV_PARSE_ERROR)
        {
            display_error("Parse Error");
        }
        else
        {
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
