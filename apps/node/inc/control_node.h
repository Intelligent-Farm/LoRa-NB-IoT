/**
 * @file    control_node.h
 * @brief   采集节点侧下行控制指令轮询接口
 */
#ifndef CONTROL_NODE_H
#define CONTROL_NODE_H

#include <stdint.h>
#include "transmission_types.h"

/**
 * @brief  采集节点轮询 LoRa 下行控制指令、驱动演示 LED（PC13）并上报执行回执 ACK
 * @retval TRANS_OK    处理成功或当前无新指令
 * @retval TRANS_BUSY  回执上报时 LoRa 忙，已保留待下次轮询重试
 * @retval TRANS_ERROR 指令解析失败、设备不支持或回执发送失败
 */
uint8_t control_node_poll(void);

#endif /* CONTROL_NODE_H */
