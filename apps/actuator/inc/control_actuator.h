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
 * @brief   初始化执行器输出外设（继电器/风扇/水泵/补光灯/电磁阀）
 * @param   无
 * @retval  无
 */
void control_actuator_init(void);

/**
 * @brief   轮询 LoRa 下行控制指令并分发至对应执行机构
 * @param   无
 * @retval  TRANS_OK    : 处理成功或当前无新指令
 *          TRANS_ERROR : 指令解析失败或设备类型不支持
 */
uint8_t control_actuator_poll(void);

#endif /* CONTROL_ACTUATOR_H */
