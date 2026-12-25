/**
 * @file    control_gateway.h
 * @brief   网关侧 MQTT <-> LoRa 控制指令转发与执行回执（ACK）上报接口
 */
#ifndef CONTROL_GATEWAY_H
#define CONTROL_GATEWAY_H

#include <stdint.h>
#include "control_data.h"
#include "transmission_types.h"

/**
 * @brief   登记一条来自 LoRa 的远端控制执行回执 ACK，待网关通过 NB-IoT 发布至云端
 * @param   ack : 待上报的控制执行回执指针
 * @retval  无
 */
void control_gateway_enqueue_ack(const control_ack_t *ack);

/**
 * @brief   网关双向控制轮询：
 *          1) 接收云端 MQTT 下行控制并通过 LoRa 转发（LoRa 忙时缓存重试）；
 *          2) 将队列中来自 LoRa 的控制执行 ACK 通过 NB-IoT 发布到 farm/control/ack。
 * @param   无
 * @retval  TRANS_OK    : 处理成功或暂无待转发任务
 *          TRANS_BUSY  : 模块正忙，已缓存待下次轮询重试
 *          TRANS_ERROR : 指令解析/类型校验或收发失败
 */
uint8_t control_gateway_poll(void);

#endif /* CONTROL_GATEWAY_H */
