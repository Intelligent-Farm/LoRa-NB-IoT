/**
 * @file    control_gateway.c
 * @brief   网关侧 MQTT <-> LoRa 控制转发、云端规则同步与断网边缘控制队列实现
 */
#include "control_gateway.h"
#include <string.h>
#include "delay.h"
#include "display.h"
#include "edge_automation.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"

#define CONTROL_LORA_RETRY_TIMEOUT_MS 1200U /**< LoRa 下行控制帧未收到节点 ACK 时的重传间隔（毫秒） */
#define CONTROL_LORA_MAX_RETRIES      2U    /**< LoRa 下行控制帧最大自动重传次数 */
#define CONTROL_CMD_QUEUE_CAP         6U    /**< 待下发 LoRa 控制指令环形队列容量（覆盖全部 5 路执行器） */
#define CONTROL_ACK_QUEUE_CAP         6U    /**< 待上报云端 ACK 回执环形队列容量（覆盖全部 5 路执行器） */

static control_ack_t s_ack_queue[CONTROL_ACK_QUEUE_CAP]; /**< 待上报云端的控制执行回执环形队列 */
static uint8_t s_ack_q_head = 0U;                        /**< 回执队列写索引 */
static uint8_t s_ack_q_tail = 0U;                        /**< 回执队列读索引 */
static uint8_t s_ack_q_count = 0U;                       /**< 当前排队待上报回执数 */

static control_cmd_t s_cmd_queue[CONTROL_CMD_QUEUE_CAP]; /**< 待下发 LoRa 控制指令环形队列 */
static uint8_t s_cmd_q_head = 0U;                        /**< 队列写索引 */
static uint8_t s_cmd_q_tail = 0U;                        /**< 队列读索引 */
static uint8_t s_cmd_q_count = 0U;                       /**< 当前排队指令数 */

static control_cmd_t s_inflight_cmd = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF}; /**< 已下发但尚未收到 ACK 的在途控制指令 */
static uint8_t s_inflight_active = 0U;                                              /**< 是否存在正在等待 ACK 的在途控制指令（1：在途） */
static uint8_t s_inflight_retries_left = 0U;                                        /**< 在途控制指令剩余 LoRa 重传次数 */
static uint32_t s_inflight_sent_ms = 0U;                                            /**< 最近一次下发在途指令的系统时间戳（毫秒） */

/**
 * @brief  向待上报云端 ACK 队列入队回执（同设备原地更新为最新状态，满队时覆盖最旧项）
 * @param[in] ack 待入队执行回执指针
 */
static void control_ack_queue_push(const control_ack_t *ack)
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

/**
 * @brief  向待下发 LoRa 控制队列追加指令（若队列已有同设备指令则原地覆盖为最新目标状态）
 * @param[in] cmd 待入队控制指令指针
 * @retval 1 入队或合并更新成功
 * @retval 0 参数非法或队列已满
 */
static uint8_t control_queue_push(const control_cmd_t *cmd)
{
    uint8_t i;

    if (cmd == NULL || cmd->device == CONTROL_DEVICE_UNKNOWN)
    {
        return 0U;
    }

    for (i = 0U; i < s_cmd_q_count; i++)
    {
        uint8_t idx = (uint8_t)((s_cmd_q_tail + i) % CONTROL_CMD_QUEUE_CAP);
        if (s_cmd_queue[idx].device == cmd->device)
        {
            s_cmd_queue[idx].state = cmd->state;
            return 1U;
        }
    }

    if (s_cmd_q_count >= CONTROL_CMD_QUEUE_CAP)
    {
        return 0U;
    }

    s_cmd_queue[s_cmd_q_head] = *cmd;
    s_cmd_q_head = (uint8_t)((s_cmd_q_head + 1U) % CONTROL_CMD_QUEUE_CAP);
    s_cmd_q_count++;
    return 1U;
}

void control_gateway_enqueue_ack(const control_ack_t *ack)
{
    uint8_t matched_inflight = 0U;

    if (ack == NULL)
    {
        return;
    }

    /* 收到匹配在途控制指令的节点回执后，立即结束在途等待并停止后续 LoRa 重传 */
    if (s_inflight_active != 0U &&
        ack->device == s_inflight_cmd.device &&
        ack->state == s_inflight_cmd.state)
    {
        s_inflight_active = 0U;
        s_inflight_retries_left = 0U;
        matched_inflight = 1U;
    }

    /* 同步执行器最新状态给边缘引擎：非本网关在途指令的 ACK 视为执行端现场手动操作，触发退避保护；
     * 若执行端回报执行失败（ok == 0），清除该设备的乐观状态以允许后续重试 */
    if (ack->ok != 0U)
    {
        edge_automation_notify_device_state(ack->device, ack->state,
                                            matched_inflight ? 0U : 1U, get_ms());
    }
    else
    {
        edge_automation_invalidate_device_state(ack->device);
    }

    /* 仅在 NB-IoT 在线时排队上报云端 ACK，避免断网期间反复触发 NB Send Error */
    if (g_nb_mqtt_connected)
    {
        control_ack_queue_push(ack);
    }
}

uint8_t control_gateway_enqueue_edge_cmd(const control_cmd_t *cmd)
{
    return control_queue_push(cmd);
}

uint8_t control_gateway_poll(void)
{
    static char s_rules_buf[EDGE_RULES_JSON_MAX_LEN + 1U];
    control_cmd_t incoming;
    uint8_t status;
    uint8_t result = TRANS_OK;
    uint8_t i;

    /* 1. 接收云端下行消息（同时处理单设备控制指令与边缘规则同步帧） */
    for (i = 0U; i < 4U; i++)
    {
        status = transmission_nbiot_receive_downlink(&incoming, s_rules_buf, sizeof(s_rules_buf));
        if (status == TRANS_RECV_NO_DATA)
        {
            break;
        }
        if (status == TRANS_RECV_RULES)
        {
            edge_ruleset_t parsed_rules;
            if (edge_automation_parse_json(s_rules_buf, strlen(s_rules_buf), &parsed_rules))
            {
                (void)edge_automation_apply_and_save(&parsed_rules);
                display_force_refresh();
            }
            else
            {
                result = TRANS_ERROR;
            }
            continue;
        }
        if (status != TRANS_RECV_OK || incoming.device == CONTROL_DEVICE_UNKNOWN)
        {
            result = TRANS_ERROR;
            continue;
        }
        (void)control_queue_push(&incoming);
        /* 仅当新云端指令覆盖同一设备时取消旧在途重传，避免并发多设备指令互相误杀 */
        if (s_inflight_active != 0U && incoming.device == s_inflight_cmd.device)
        {
            s_inflight_active = 0U;
            s_inflight_retries_left = 0U;
        }
    }

    /* 2. 将待转发指令通过 LoRa 下发；存在在途未确认指令时等待 ACK 或超时重传，避免并发碰撞 */
    if (s_cmd_q_count > 0U && s_inflight_active == 0U)
    {
        control_cmd_t next_cmd = s_cmd_queue[s_cmd_q_tail];
        status = transmission_lora_send_control(&next_cmd);
        if (status == TRANS_BUSY)
        {
            if (result != TRANS_ERROR)
            {
                result = TRANS_BUSY;
            }
        }
        else
        {
            s_cmd_q_tail = (uint8_t)((s_cmd_q_tail + 1U) % CONTROL_CMD_QUEUE_CAP);
            s_cmd_q_count--;
            if (status == TRANS_OK)
            {
                s_inflight_cmd = next_cmd;
                s_inflight_active = 1U;
                s_inflight_retries_left = CONTROL_LORA_MAX_RETRIES;
                s_inflight_sent_ms = get_ms();
            }
            else
            {
                edge_automation_invalidate_device_state(next_cmd.device);
                result = TRANS_ERROR;
            }
        }
    }
    else if (s_inflight_active != 0U &&
             (uint32_t)(get_ms() - s_inflight_sent_ms) >= CONTROL_LORA_RETRY_TIMEOUT_MS)
    {
        if (s_inflight_retries_left > 0U)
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
                edge_automation_invalidate_device_state(s_inflight_cmd.device);
                s_inflight_active = 0U;
                s_inflight_retries_left = 0U;
                result = TRANS_ERROR;
            }
        }
        else
        {
            /* 末次重传的 ACK 等待窗口已超时且未收到回执：释放通道并回滚乐观状态以允许后续重试 */
            edge_automation_invalidate_device_state(s_inflight_cmd.device);
            s_inflight_active = 0U;
        }
    }

    /* 3. 将远端回传的控制执行 ACK 队列通过 NB-IoT 上报至 farm/control/ack（离线时跳过并清空） */
    if (s_ack_q_count > 0U)
    {
        if (!g_nb_mqtt_connected)
        {
            s_ack_q_head = 0U;
            s_ack_q_tail = 0U;
            s_ack_q_count = 0U;
        }
        else
        {
            status = transmission_nbiot_send_control_ack(&s_ack_queue[s_ack_q_tail]);
            if (status == TRANS_BUSY)
            {
                if (result != TRANS_ERROR)
                {
                    result = TRANS_BUSY;
                }
            }
            else
            {
                s_ack_q_tail = (uint8_t)((s_ack_q_tail + 1U) % CONTROL_ACK_QUEUE_CAP);
                s_ack_q_count--;
                if (status != TRANS_OK)
                {
                    result = TRANS_ERROR;
                }
            }
        }
    }

    return result;
}
