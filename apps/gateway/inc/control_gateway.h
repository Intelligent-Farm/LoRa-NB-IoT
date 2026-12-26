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
 * @brief  登记一条来自 LoRa 的远端控制执行回执 ACK，待网关通过 NB-IoT 发布至云端
 * @param[in] ack 待上报的控制执行回执结构体指针
 */
void control_gateway_enqueue_ack(const control_ack_t *ack);

/**
 * @brief  执行网关双向控制轮询（MQTT 下行控制转发 LoRa + 队列中 ACK 上报云端）
 * @retval TRANS_OK    处理成功或暂无待转发任务
 * @retval TRANS_BUSY  底层模块正忙，已缓存待下次轮询重试
 * @retval TRANS_ERROR 指令解析、设备校验或收发失败
 */
uint8_t control_gateway_poll(void);

#endif /* CONTROL_GATEWAY_H */
