/**
 * @file    control_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行与 LoRa ACK 回执上报骨架实现
 */
#include "control_actuator.h"
#include "led.h"
#include "lora_transmission.h"

void control_actuator_init(void)
{
    /* TODO(Step 2): 初始化继电器/水泵/风扇/补光灯/电磁阀对应 GPIO */
}

uint8_t control_actuator_poll(void)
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

        switch (command.device)
        {
        case CONTROL_DEVICE_FAN:
            /* 占位演示：后续替换为真实风扇控制引脚 */
            led_set(command.state == CONTROL_STATE_ON);
            s_pending_ack.ok = 1U;
            break;

        case CONTROL_DEVICE_PUMP:
        case CONTROL_DEVICE_LIGHT:
        case CONTROL_DEVICE_VALVE:
        case CONTROL_DEVICE_RELAY:
            /* TODO(Step 2): 接入各路实际执行器 GPIO 输出 */
            s_pending_ack.ok = 1U;
            break;

        default:
            s_pending_ack.ok = 0U;
            result = TRANS_ERROR;
            break;
        }
        s_has_pending_ack = 1U;
    }
    else if (status != TRANS_RECV_NO_DATA)
    {
        result = TRANS_ERROR;
    }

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
