/**
 * @file    control_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行骨架实现
 */
#include "control_actuator.h"
#include "lora_transmission.h"
#include "led.h"

void control_actuator_init(void)
{
    /* TODO(Step 2): 初始化继电器/水泵/风扇/补光灯/电磁阀对应 GPIO */
}

uint8_t control_actuator_poll(void)
{
    control_cmd_t command;
    uint8_t status = transmission_lora_receive_control(&command);
    if (status == TRANS_RECV_NO_DATA)
        return TRANS_OK;
    if (status != TRANS_RECV_OK)
        return TRANS_ERROR;

    switch (command.device)
    {
        case CONTROL_DEVICE_FAN:
            /* 占位演示：后续替换为真实风扇控制引脚 */
            led_set(command.state == CONTROL_STATE_ON);
            return TRANS_OK;

        case CONTROL_DEVICE_PUMP:
        case CONTROL_DEVICE_LIGHT:
        case CONTROL_DEVICE_VALVE:
        case CONTROL_DEVICE_RELAY:
            /* TODO(Step 2): 接入各路实际执行器 GPIO 输出 */
            return TRANS_OK;

        default:
            return TRANS_ERROR;
    }
}
