/**
 * @file    control_node.c
 * @brief   采集节点侧下行控制指令轮询实现
 */
#include "control_node.h"
#include "led.h"
#include "lora_transmission.h"

uint8_t control_node_poll(void)
{
    control_cmd_t command;
    uint8_t status = transmission_lora_receive_control(&command);
    if (status == TRANS_RECV_NO_DATA)
        return TRANS_OK;
    if (status != TRANS_RECV_OK || command.device != CONTROL_DEVICE_FAN)
        return TRANS_ERROR;

    /* 仅演示风扇开关；PC13 为低电平点亮的板载 LED。 */
    led_set(command.state == CONTROL_STATE_ON);
    return TRANS_OK;
}
