/**
 * @file    control_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行与 LoRa ACK 回执上报实现
 */
#include "control_actuator.h"
#include <stddef.h>
#include <string.h>
#include "lora_transmission.h"

#define CONTROL_ACK_QUEUE_CAP 6U /**< 待上报 LoRa 回执环形队列容量（覆盖全部 5 路执行器并防连按覆盖） */

/**
 * @brief  执行器节点本地缓存的各通道开关状态与指令计数
 */
static actuator_display_status_t s_actuator_state = {0};
static control_ack_t s_ack_queue[CONTROL_ACK_QUEUE_CAP]; /**< 待通过 LoRa 上报给网关的执行回执环形队列 */
static uint8_t s_ack_q_head = 0U;                        /**< 回执队列写索引 */
static uint8_t s_ack_q_tail = 0U;                        /**< 回执队列读索引 */
static uint8_t s_ack_q_count = 0U;                       /**< 当前排队待发送回执数 */

/**
 * @brief  向待上报 LoRa 回执队列入队一条回执（同设备原地更新为最新状态，满队时覆盖最旧项）
 * @param[in] ack 待入队执行回执指针
 */
static void control_actuator_ack_push(const control_ack_t *ack)
{
    uint8_t i;

    if (ack == NULL)
    {
        return;
    }

    for (i = 0U; i < s_ack_q_count; i++)
    {
        uint8_t idx = (uint8_t)((s_ack_q_tail + i) % CONTROL_ACK_QUEUE_CAP);
        if (s_ack_queue[idx].device == ack->device)
        {
            s_ack_queue[idx].state = ack->state;
            s_ack_queue[idx].ok = ack->ok;
            return;
        }
    }

    if (s_ack_q_count >= CONTROL_ACK_QUEUE_CAP)
    {
        s_ack_q_tail = (uint8_t)((s_ack_q_tail + 1U) % CONTROL_ACK_QUEUE_CAP);
        s_ack_q_count--;
    }

    s_ack_queue[s_ack_q_head] = *ack;
    s_ack_q_head = (uint8_t)((s_ack_q_head + 1U) % CONTROL_ACK_QUEUE_CAP);
    s_ack_q_count++;
}

void control_actuator_init(void)
{
    memset(&s_actuator_state, 0, sizeof(s_actuator_state));
    memset(s_ack_queue, 0, sizeof(s_ack_queue));
    s_ack_q_head = 0U;
    s_ack_q_tail = 0U;
    s_ack_q_count = 0U;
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
        control_ack_t ack;
        ack.device = device;
        ack.state = next_state;
        ack.ok = 1U;
        control_actuator_ack_push(&ack);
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
        control_ack_t ack;
        ack.device = command.device;
        ack.state = command.state;

        if (control_actuator_apply(command.device, command.state))
        {
            s_actuator_state.cmd_count++;
            ack.ok = 1U;
        }
        else
        {
            ack.ok = 0U;
            result = TRANS_ERROR;
        }
        control_actuator_ack_push(&ack);
    }
    else if (status != TRANS_RECV_NO_DATA)
    {
        result = TRANS_ERROR;
    }

    if (s_ack_q_count > 0U)
    {
        status = transmission_lora_send_control_ack(&s_ack_queue[s_ack_q_tail]);
        if (status == TRANS_BUSY)
        {
            return (result == TRANS_ERROR) ? TRANS_ERROR : TRANS_BUSY;
        }
        s_ack_q_tail = (uint8_t)((s_ack_q_tail + 1U) % CONTROL_ACK_QUEUE_CAP);
        s_ack_q_count--;
        if (status != TRANS_OK)
        {
            return TRANS_ERROR;
        }
    }

    return result;
}
