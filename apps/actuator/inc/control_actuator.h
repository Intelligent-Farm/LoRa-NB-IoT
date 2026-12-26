/**
 * @file    control_actuator.h
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行接口骨架
 */
#ifndef CONTROL_ACTUATOR_H
#define CONTROL_ACTUATOR_H

#include <stdint.h>
#include "control_data.h"
#include "transmission_types.h"

/**
 * @brief  初始化执行器输出外设（继电器、风扇、水泵、补光灯、电磁阀）
 */
void control_actuator_init(void);

/**
 * @brief  轮询 LoRa 下行控制指令、驱动对应执行机构并上报执行回执 ACK
 * @retval TRANS_OK    处理成功或当前无新指令
 * @retval TRANS_BUSY  回执上报时 LoRa 忙，已保留待下次轮询重试
 * @retval TRANS_ERROR 指令解析失败、设备不支持或回执发送失败
 */
uint8_t control_actuator_poll(void);

#endif /* CONTROL_ACTUATOR_H */
