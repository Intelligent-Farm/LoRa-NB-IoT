/**
 * @file    display_actuator.h
 * @brief   执行器节点（DEVICE_ACTUATOR）专属 OLED 多页显示接口骨架
 */
#ifndef __DISPLAY_ACTUATOR_H
#define __DISPLAY_ACTUATOR_H

#include <stdint.h>
#include "display.h"

/* 执行器节点专属输出与链路状态 */
typedef struct {
    uint8_t  lora_ready;  /* LoRa 模块空闲状态 (1: Ready, 0: Busy) */
    uint8_t  fan_on;      /* 风扇状态 (0: OFF, 1: ON) */
    uint8_t  pump_on;     /* 水泵状态 (0: OFF, 1: ON) */
    uint8_t  light_on;    /* 补光灯状态 (0: OFF, 1: ON) */
    uint8_t  valve_on;    /* 电磁阀状态 (0: OFF, 1: ON) */
    uint8_t  relay_on;    /* 继电器状态 (0: OFF, 1: ON) */
    uint32_t cmd_count;   /* 成功执行的下行指令计数 */
} actuator_display_status_t;

/* 执行器节点显示页面枚举 */
typedef enum {
    ACTUATOR_PAGE_STATE = 0, /* 各路执行器开关状态（默认首页） */
    ACTUATOR_PAGE_LINK  = 1  /* 执行端 LoRa 接收状态 */
} actuator_display_page_t;

/**
 * @brief   刷新执行器节点 OLED 显示，支持 KEY1 按键切页
 * @param   status    : 执行器状态结构体指针（可为 NULL）
 * @param   key_value : 当前按键事件
 */
void display_actuator_update(const actuator_display_status_t *status, uint8_t key_value);

#endif /* __DISPLAY_ACTUATOR_H */
