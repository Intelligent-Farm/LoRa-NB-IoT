/**
 * @file    display_node.h
 * @brief   采集节点（DEVICE_NODE）专属 OLED 多页显示接口（不含 NB-IoT 信息）
 */
#ifndef APP_DISPLAY_NODE_H
#define APP_DISPLAY_NODE_H

#include <stdint.h>
#include "display.h"

/* 采集节点专属通信与采集状态 */
typedef struct
{
    uint8_t lora_ready;         /* LoRa 模块空闲可发送 (1: Ready, 0: Busy) */
    uint8_t sensor_valid;       /* 传感器采集是否有效 (1: OK, 0: Wait/Err) */
    uint8_t sensor_healthy_cnt; /* 当前健康传感器路数 (0 ~ 5) */
    uint32_t tx_count;          /* LoRa 成功发送帧计数 */
} node_display_status_t;

/* 采集节点显示页面枚举 */
typedef enum {
    NODE_PAGE_ENV  = 0, /* 环境数据（默认首页） */
    NODE_PAGE_SOIL = 1, /* 土壤与 CO2 数据 */
    NODE_PAGE_LINK = 2  /* 节点 LoRa 链路与发送状态 */
} node_display_page_t;

/**
 * @brief   刷新采集节点 OLED 多页面显示，支持 KEY1 按键切页
 * @param   data      : 本地采集传感器数据指针（可为 NULL）
 * @param   status    : 节点运行与 LoRa 状态指针（可为 NULL）
 * @param   key_value : 当前按键事件
 */
void display_node_update(const sensor_data_t *data, const node_display_status_t *status,
                         uint8_t key_value);

#endif /* APP_DISPLAY_NODE_H */
