/**
 * @file    main_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）主程序入口
 */
#include "stm32f10x.h"
#include "system_init.h"
#include "key.h"
#include "buzzer.h"
#include "display_gateway.h"
#include "transmission.h"
#include "control_gateway.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"

#if !defined(DEVICE_GATEWAY) || defined(DEVICE_NODE) || defined(DEVICE_ACTUATOR)
#error "main_gateway.c must only be compiled for the gateway (DEVICE_GATEWAY) target"
#endif

int main(void)
{
    system_common_init();

    /* ─── 初始化通信模块 ─── */
    transmission_lora_init();      /* 接收端必须初始化 LoRa 才能监听节点数据 */
    transmission_nbiot_init();     /* 初始化 NB-IoT 并建立 MQTT 连接 */

    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);

    /* ─── 运行状态变量 ─── */
    sensor_data_t display_data = {0};
    comm_status_t comm_status = {0};

    /* 清空 NB-IoT 入网期间 LoRa 串口累积的旧帧/半帧，避免进入主循环首拍误报 Parse Error */
    transmission_lora_flush_rx();

    while (1)
    {
        /* 1. 取出 1ms 中断锁存的按键事件 */
        uint8_t key_val = key_pop_event();

        /* 2. 先接收控制指令，再执行可能等待 AT 应答的状态查询。 */
        if (control_gateway_poll() == TRANS_ERROR)
            display_error("Control error");

        /* 2.5 NB-IoT 掉线或连续发送失败时，按节流周期自动重连 */
        uint8_t nb_maint = transmission_nbiot_maintain();
        if (nb_maint == TRANS_OK || nb_maint == TRANS_ERROR)
            display_force_refresh();

        /* 获取底层通信状态 */
        comm_status = get_comm_status();

        /* 3. 轮询接收 LoRa 节点数据 */
        uint8_t lora_recv_status = transmission_lora_receive(&display_data);

        if (lora_recv_status == TRANS_RECV_OK)
        {
            /* 收到新数据，刷新屏幕并鸣响蜂鸣器 */
            display_gateway_update(&display_data, &comm_status, key_val);
            buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_FAST, 200);

            /* 获取真实世界时间 (Unix时间戳)，打上时标用于云端数据库入库 */
            uint32_t unix_timestamp = 0;
            if (nbiot_get_timestamp(&unix_timestamp) == NBIOT_EOK)
            {
                display_data.timestamp = unix_timestamp;
            }

            /* 将带时间戳的完整数据通过 NB-IoT 转发至云端 */
            uint8_t nbiot_send_status = transmission_nbiot_send(&display_data);
            if (nbiot_send_status != TRANS_OK)
            {
                display_error("NB Send Fail");
            }
        }
        else if (lora_recv_status == TRANS_RECV_PARSE_ERROR)
        {
            display_error("Parse Error");
        }
        else
        {
            /* 4. 无新数据时，仅刷新 UI 的通信信号状态和按键响应 */
            display_gateway_update(&display_data, &comm_status, key_val);
        }

        /* 处理查询/上传期间缓存的指令，或重试 LoRa 忙时未发出的指令。 */
        if (control_gateway_poll() == TRANS_ERROR)
            display_error("Control error");

        /* 休眠等待中断，降低系统整体功耗 */
        __WFI();
    }
}
