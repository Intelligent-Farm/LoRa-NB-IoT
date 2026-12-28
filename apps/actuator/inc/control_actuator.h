/**
 * @file    control_actuator.h
 * @brief   执行器节点（DEVICE_ACTUATOR）下行控制执行与状态查询接口
 */
#ifndef CONTROL_ACTUATOR_H
#define CONTROL_ACTUATOR_H

#include <stdint.h>
#include "control_data.h"
#include "display_actuator.h"
#include "transmission_types.h"

/**
 * @brief  初始化执行器通道状态与输出外设（默认全部置于安全关闭状态）
 */
void control_actuator_init(void);

/**
 * @brief  应用单路执行器开关状态
 * @param[in] device 目标执行器设备枚举（风扇/水泵/补光灯/电磁阀/继电器）
 * @param[in] state  目标开关状态（CONTROL_STATE_OFF 或 CONTROL_STATE_ON）
 * @retval 1 设备通道合法且已执行
 * @retval 0 设备通道不受支持
 */
uint8_t control_actuator_apply(control_device_t device, control_state_t state);

/**
 * @brief  本地翻转指定执行器通道开关状态，并按需排队上报回执同步云端
 * @param[in] device   目标执行器设备枚举（风扇/水泵/补光灯/电磁阀/继电器）
 * @param[in] sync_ack 是否排队发送 LoRa 回执以同步网关与云端（1：同步，0：仅本地）
 * @retval 1 设备通道合法且已翻转
 * @retval 0 设备通道不受支持
 */
uint8_t control_actuator_toggle_local(control_device_t device, uint8_t sync_ack);

/**
 * @brief  读取当前各路执行器开关状态与累计执行次数（不覆盖 out_status->lora_ready 与 selected_index）
 * @param[out] out_status 执行器显示状态结构体输出指针
 */
void control_actuator_get_status(actuator_display_status_t *out_status);

/**
 * @brief  轮询 LoRa 下行控制指令、驱动对应执行机构并上报执行回执 ACK
 * @retval TRANS_OK    处理成功或当前无新指令
 * @retval TRANS_BUSY  回执上报时 LoRa 忙，已保留待下次轮询重试
 * @retval TRANS_ERROR 指令解析失败、设备不支持或回执发送失败
 */
uint8_t control_actuator_poll(void);

#endif /* CONTROL_ACTUATOR_H */
