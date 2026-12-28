/**
 * @file    control_gateway.c
 * @brief   网关侧 MQTT -> LoRa 控制转发（带 ACK 确认重传）与 LoRa ACK -> MQTT 回执上报实现
 */
#include "control_gateway.h"
#include "delay.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"

#define CONTROL_LORA_RETRY_TIMEOUT_MS 1200U /**< LoRa 下行控制帧未收到节点 ACK 时的重传间隔（毫秒） */
#define CONTROL_LORA_MAX_RETRIES      2U    /**< LoRa 下行控制帧最大自动重传次数 */

static control_ack_t s_pending_ack;       /**< 待上报云端的控制执行回执缓存 */
static uint8_t s_has_pending_ack = 0U;    /**< 是否存在待上报的控制回执（1：待发） */
static control_cmd_t s_inflight_cmd;      /**< 已下发但尚未收到 ACK 的在途控制指令 */
static uint8_t s_inflight_retries_left = 0U; /**< 在途控制指令剩余 LoRa 重传次数 */
static uint32_t s_inflight_sent_ms = 0U;  /**< 最近一次下发在途指令的系统时间戳（毫秒） */

void control_gateway_enqueue_ack(const control_ack_t *ack)
{
    if (ack == NULL)
    {
        return;
    }

    /* 收到匹配在途控制指令的节点回执后，立即停止后续 LoRa 重传 */
    if (s_inflight_retries_left > 0U &&
        ack->device == s_inflight_cmd.device &&
        ack->state == s_inflight_cmd.state)
    {
        s_inflight_retries_left = 0U;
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

    /* 1. 接收云端下行控制指令：每次最多处理 4 条，保留最新目标状态 */
    for (i = 0U; i < 4U; i++)
    {
        status = transmission_nbiot_receive_control(&incoming);
        if (status == TRANS_RECV_NO_DATA)
        {
            break;
        }
        if (status != TRANS_RECV_OK || incoming.device == CONTROL_DEVICE_UNKNOWN)
        {
            result = TRANS_ERROR;
            continue;
        }
        s_pending_cmd = incoming;
        s_has_pending_cmd = 1U;
        /* 新云端指令到达时取消旧在途指令的重传 */
        s_inflight_retries_left = 0U;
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
            if (status == TRANS_OK)
            {
                s_inflight_cmd = s_pending_cmd;
                s_inflight_retries_left = CONTROL_LORA_MAX_RETRIES;
                s_inflight_sent_ms = get_ms();
            }
            else
            {
                result = TRANS_ERROR;
            }
        }
    }
    else if (s_inflight_retries_left > 0U &&
             (uint32_t)(get_ms() - s_inflight_sent_ms) >= CONTROL_LORA_RETRY_TIMEOUT_MS)
    {
        /* 1.2s 内未收到节点 ACK 时重发控制帧，规避与 3s 周期 LoRa 上行碰撞 */
        status = transmission_lora_send_control(&s_inflight_cmd);
        if (status == TRANS_BUSY)
        {
            if (result != TRANS_ERROR)
            {
                result = TRANS_BUSY;
            }
        }
        else if (status == TRANS_OK)
        {
            s_inflight_retries_left--;
            s_inflight_sent_ms = get_ms();
        }
        else
        {
            s_inflight_retries_left = 0U;
            result = TRANS_ERROR;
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
