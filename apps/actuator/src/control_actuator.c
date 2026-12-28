/**
 * @file    control_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行与 LoRa ACK 回执上报实现
 */
#include "control_actuator.h"
#include <stddef.h>
#include <string.h>
#include "lora_transmission.h"

/**
 * @brief  执行器节点本地缓存的各通道开关状态与指令计数
 */
static actuator_display_status_t s_actuator_state = {0};
static control_ack_t s_pending_ack = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF, 0U}; /**< 待通过 LoRa 上报给网关的执行回执 */
static uint8_t s_has_pending_ack = 0U;    /**< 是否存在尚未发送完成的回执（1：待发） */

void control_actuator_init(void)
{
    memset(&s_actuator_state, 0, sizeof(s_actuator_state));
    memset(&s_pending_ack, 0, sizeof(s_pending_ack));
    s_has_pending_ack = 0U;
    /* 待外设硬件到位后，在此初始化风扇/水泵/补光灯/电磁阀/继电器底层驱动 */
}

uint8_t control_actuator_apply(control_device_t device, control_state_t state)
{
    uint8_t on = (state == CONTROL_STATE_ON) ? 1U : 0U;

    switch (device)
    {
    case CONTROL_DEVICE_FAN:
        s_actuator_state.fan_on = on;
        break;

    case CONTROL_DEVICE_PUMP:
        s_actuator_state.pump_on = on;
        break;

    case CONTROL_DEVICE_LIGHT:
        s_actuator_state.light_on = on;
        break;

    case CONTROL_DEVICE_VALVE:
        s_actuator_state.valve_on = on;
        break;

    case CONTROL_DEVICE_RELAY:
        s_actuator_state.relay_on = on;
        break;

    default:
        return 0U;
    }

    return 1U;
}

uint8_t control_actuator_toggle_local(control_device_t device, uint8_t sync_ack)
{
    uint8_t current_on = 0U;
    control_state_t next_state;

    switch (device)
    {
    case CONTROL_DEVICE_FAN:
        current_on = s_actuator_state.fan_on;
        break;

    case CONTROL_DEVICE_PUMP:
        current_on = s_actuator_state.pump_on;
        break;

    case CONTROL_DEVICE_LIGHT:
        current_on = s_actuator_state.light_on;
        break;

    case CONTROL_DEVICE_VALVE:
        current_on = s_actuator_state.valve_on;
        break;

    case CONTROL_DEVICE_RELAY:
        current_on = s_actuator_state.relay_on;
        break;

    default:
        return 0U;
    }

    next_state = (current_on != 0U) ? CONTROL_STATE_OFF : CONTROL_STATE_ON;
    if (!control_actuator_apply(device, next_state))
    {
        return 0U;
    }

    s_actuator_state.cmd_count++;
    if (sync_ack != 0U)
    {
        s_pending_ack.device = device;
        s_pending_ack.state = next_state;
        s_pending_ack.ok = 1U;
        s_has_pending_ack = 1U;
    }

    return 1U;
}

void control_actuator_get_status(actuator_display_status_t *out_status)
{
    if (out_status == NULL)
    {
        return;
    }

    out_status->fan_on = s_actuator_state.fan_on;
    out_status->pump_on = s_actuator_state.pump_on;
    out_status->light_on = s_actuator_state.light_on;
    out_status->valve_on = s_actuator_state.valve_on;
    out_status->relay_on = s_actuator_state.relay_on;
    out_status->cmd_count = s_actuator_state.cmd_count;
}

uint8_t control_actuator_poll(void)
{
    control_cmd_t command;
    uint8_t status;
    uint8_t result = TRANS_OK;

    status = transmission_lora_receive_control(&command);
    if (status == TRANS_RECV_OK)
    {
        s_pending_ack.device = command.device;
        s_pending_ack.state = command.state;

        if (control_actuator_apply(command.device, command.state))
        {
            s_actuator_state.cmd_count++;
            s_pending_ack.ok = 1U;
        }
        else
        {
            s_pending_ack.ok = 0U;
            result = TRANS_ERROR;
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
