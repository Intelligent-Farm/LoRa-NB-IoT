/**
 * @file    control_gateway.c
 * @brief   网关侧 MQTT -> LoRa 控制转发与 LoRa ACK -> MQTT 回执上报实现
 */
#include "control_gateway.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"

static control_ack_t s_pending_ack;
static uint8_t s_has_pending_ack = 0U;

void control_gateway_enqueue_ack(const control_ack_t *ack)
{
    if (ack == NULL)
    {
        return;
    }
    s_pending_ack = *ack;
    s_has_pending_ack = 1U;
}

uint8_t control_gateway_poll(void)
{
    static control_cmd_t s_pending_cmd;
    static uint8_t s_has_pending_cmd = 0U;
    control_cmd_t incoming;
    uint8_t status;
    uint8_t result = TRANS_OK;
    uint8_t i;

    /* 1. 接收云端下行控制指令：每次最多处理 4 条，单风扇演示只保留最新目标状态 */
    for (i = 0U; i < 4U; i++)
    {
        status = transmission_nbiot_receive_control(&incoming);
        if (status == TRANS_RECV_NO_DATA)
        {
            break;
        }
        if (status != TRANS_RECV_OK || incoming.device != CONTROL_DEVICE_FAN)
        {
            result = TRANS_ERROR;
            continue;
        }
        s_pending_cmd = incoming;
        s_has_pending_cmd = 1U;
    }

    /* 2. 将待转发指令通过 LoRa 下发；AUX 忙时保留到下拍重试 */
    if (s_has_pending_cmd)
    {
        status = transmission_lora_send_control(&s_pending_cmd);
        if (status == TRANS_BUSY)
        {
            if (result != TRANS_ERROR)
            {
                result = TRANS_BUSY;
            }
        }
        else
        {
            s_has_pending_cmd = 0U;
            if (status != TRANS_OK)
            {
                result = TRANS_ERROR;
            }
        }
    }

    /* 3. 将远端回传的控制执行 ACK 通过 NB-IoT 上报至 farm/control/ack */
    if (s_has_pending_ack)
    {
        status = transmission_nbiot_send_control_ack(&s_pending_ack);
        if (status == TRANS_BUSY)
        {
            if (result != TRANS_ERROR)
            {
                result = TRANS_BUSY;
            }
        }
        else
        {
            s_has_pending_ack = 0U;
            if (status != TRANS_OK)
            {
                result = TRANS_ERROR;
            }
        }
    }

    return result;
}
