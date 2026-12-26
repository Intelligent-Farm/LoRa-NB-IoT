/**
 * @file    display_gateway.h
 * @brief   网关端（DEVICE_GATEWAY）专属 OLED 多页显示接口
 */
#ifndef APP_DISPLAY_GATEWAY_H
#define APP_DISPLAY_GATEWAY_H

#include <stdint.h>
#include "display.h"
#include "transmission_types.h"

/**
 * @brief  网关端 OLED 显示页面枚举
 */
typedef enum {
    GATEWAY_PAGE_ENV  = 0, /**< 远端节点环境数据页 */
    GATEWAY_PAGE_SOIL = 1, /**< 远端节点土壤与 CO2 数据页 */
    GATEWAY_PAGE_COMM = 2  /**< 网关 LoRa + NB-IoT 联网状态页（默认首页） */
} gateway_display_page_t;

/**
 * @brief  刷新网关端 OLED 多页面显示，支持 KEY1 按键切页
 * @param[in] data      最近收到的节点传感器数据指针（可为 NULL）
 * @param[in] comm      网关 LoRa / NB-IoT 通信状态指针（可为 NULL）
 * @param[in] key_value 当前按键事件键值
 */
void display_gateway_update(const sensor_data_t *data, const comm_status_t *comm,
                            uint8_t key_value);

#endif /* APP_DISPLAY_GATEWAY_H */
