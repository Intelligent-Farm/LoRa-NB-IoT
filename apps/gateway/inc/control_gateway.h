/**
 * @file    control_gateway.h
 * @brief   网关侧 MQTT -> LoRa 控制指令转发接口
 */
#ifndef CONTROL_GATEWAY_H
#define CONTROL_GATEWAY_H

#include <stdint.h>
#include "transmission_types.h"

/**
 * @brief   网关接收 MQTT fan 指令并通过 LoRa 转发；LoRa 忙时保留最新目标状态等待下次轮询
 * @param   无
 * @retval  TRANS_OK    : 处理成功或暂无待转发指令（不代表远端已执行）
 *          TRANS_BUSY  : LoRa 模块正忙，已缓存待下次重试
 *          TRANS_ERROR : 指令解析/类型校验或转发失败
 */
uint8_t control_gateway_poll(void);

#endif /* CONTROL_GATEWAY_H */
