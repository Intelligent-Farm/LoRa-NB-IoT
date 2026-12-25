/**
 * @file    control_data.h
 * @brief   云端下行控制指令与执行回执（ACK）数据类型定义
 */
#ifndef CONTROL_DATA_H
#define CONTROL_DATA_H

#include <stdint.h>

/* 单节点、每类设备各一个，直接通过类型定位设备。 */
typedef enum {
    CONTROL_DEVICE_UNKNOWN = 0,
    CONTROL_DEVICE_FAN,
    CONTROL_DEVICE_PUMP,
    CONTROL_DEVICE_LIGHT,
    CONTROL_DEVICE_VALVE,
    CONTROL_DEVICE_RELAY
} control_device_t;

typedef enum {
    CONTROL_STATE_OFF = 0,
    CONTROL_STATE_ON  = 1
} control_state_t;

typedef struct
{
    control_device_t device;
    control_state_t state;
} control_cmd_t;

/* 下行控制执行回执（ACK）结构体 */
typedef struct
{
    control_device_t device;
    control_state_t state;
    uint8_t ok; /* 1: 执行成功，0: 执行失败/设备不支持 */
} control_ack_t;

#endif /* CONTROL_DATA_H */
