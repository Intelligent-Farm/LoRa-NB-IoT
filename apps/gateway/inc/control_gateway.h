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
 * @brief  登记一条来自 LoRa 的远端控制执行回执 ACK，更新边缘状态并按需上报云端
 * @param[in] ack 待处理的控制执行回执结构体指针
 */
void control_gateway_enqueue_ack(const control_ack_t *ack);

/**
 * @brief  入队一条网关断网边缘联动产生的本地控制指令，待通过 LoRa 下发至执行端
 * @param[in] cmd 待下发的控制指令结构体指针
 * @retval 1 入队成功
 * @retval 0 参数非法或指令队列已满
 */
uint8_t control_gateway_enqueue_edge_cmd(const control_cmd_t *cmd);

/**
 * @brief  执行网关双向控制轮询（MQTT 下行控制/规则同步 + LoRa 控制队列下发与重传 + ACK 上报云端）
 * @retval TRANS_OK    处理成功或暂无待转发任务
 * @retval TRANS_BUSY  底层模块正忙，已缓存待下次轮询重试
 * @retval TRANS_ERROR 指令解析、设备校验或收发失败
 */
uint8_t control_gateway_poll(void);

#endif /* CONTROL_GATEWAY_H */
