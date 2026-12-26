/**
 * @file    control_data.h
 * @brief   云端下行控制指令与执行回执（ACK）数据类型定义
 */
#ifndef CONTROL_DATA_H
#define CONTROL_DATA_H

#include <stdint.h>

/**
 * @brief  受控执行器设备类型枚举（单节点每类设备各一个，按类型定位）
 */
typedef enum {
    CONTROL_DEVICE_UNKNOWN = 0, /**< 未知/非法设备 */
    CONTROL_DEVICE_FAN,         /**< 风扇 */
    CONTROL_DEVICE_PUMP,        /**< 水泵 */
    CONTROL_DEVICE_LIGHT,       /**< 补光灯 */
    CONTROL_DEVICE_VALVE,       /**< 电磁阀 */
    CONTROL_DEVICE_RELAY        /**< 通用继电器 */
} control_device_t;

/**
 * @brief  执行器开关目标状态枚举
 */
typedef enum {
    CONTROL_STATE_OFF = 0, /**< 关闭 */
    CONTROL_STATE_ON  = 1  /**< 开启 */
} control_state_t;

/**
 * @brief  下行控制指令结构体
 */
typedef struct
{
    control_device_t device; /**< 目标执行器设备类型 */
    control_state_t state;   /**< 目标开关状态 */
} control_cmd_t;

/**
 * @brief  下行控制执行回执（ACK）结构体
 */
typedef struct
{
    control_device_t device; /**< 已执行的设备类型 */
    control_state_t state;   /**< 已执行的目标状态 */
    uint8_t ok;              /**< 执行结果（1：成功，0：失败或设备不支持） */
} control_ack_t;

#endif /* CONTROL_DATA_H */
