/**
 * @file    control_node.c
 * @brief   采集节点侧下行控制指令轮询执行与 LoRa ACK 回执上报实现
 */
#include "control_node.h"
#include "led.h"
#include "lora_transmission.h"

uint8_t control_node_poll(void)
{
    static control_ack_t s_pending_ack;
    static uint8_t s_has_pending_ack = 0U;
    control_cmd_t command;
    uint8_t status;
    uint8_t result = TRANS_OK;

    status = transmission_lora_receive_control(&command);
    if (status == TRANS_RECV_OK)
    {
        s_pending_ack.device = command.device;
        s_pending_ack.state = command.state;

        if (command.device == CONTROL_DEVICE_FAN)
        {
            /* 仅演示风扇开关；PC13 为低电平点亮的板载 LED */
            led_set(command.state == CONTROL_STATE_ON);
            s_pending_ack.ok = 1U;
        }
        else
        {
            /* 不支持的设备如实回传 ok=0 否定回执 */
            s_pending_ack.ok = 0U;
            result = TRANS_ERROR;
        }
        s_has_pending_ack = 1U;
    }
    else if (status != TRANS_RECV_NO_DATA)
    {
        result = TRANS_ERROR;
    }

    /* 若有待发送的执行回执，优先通过 LoRa 发回网关；AUX 忙时保留到下次轮询重试 */
    if (s_has_pending_ack)
    {
        status = transmission_lora_send_control_ack(&s_pending_ack);
        if (status == TRANS_BUSY)
        {
            return (result == TRANS_ERROR) ? TRANS_ERROR : TRANS_BUSY;
        }
        s_has_pending_ack = 0U;
        if (status != TRANS_OK)
        {
            return TRANS_ERROR;
        }
    }

    return result;
}
