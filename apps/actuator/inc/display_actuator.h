/**
 * @file    display_actuator.h
 * @brief   执行器节点（DEVICE_ACTUATOR）专属 OLED 多页显示接口
 */
#ifndef APP_DISPLAY_ACTUATOR_H
#define APP_DISPLAY_ACTUATOR_H

#include <stdint.h>
#include "display.h"

/**
 * @brief  执行器节点专属输出与链路状态结构体
 */
typedef struct {
    uint8_t lora_ready; /**< LoRa 模块空闲状态（1：Ready，0：Busy） */
    uint8_t fan_on;     /**< 风扇状态（0：OFF，1：ON） */
    uint8_t pump_on;    /**< 水泵状态（0：OFF，1：ON） */
    uint8_t light_on;   /**< 补光灯状态（0：OFF，1：ON） */
    uint8_t valve_on;       /**< 电磁阀状态（0：OFF，1：ON） */
    uint8_t relay_on;       /**< 继电器状态（0：OFF，1：ON） */
    uint8_t selected_index; /**< 当前旋钮选中的通道索引（0：Fan，1：Pump，2：Light，3：Valve，4：Relay） */
    uint32_t cmd_count;     /**< 成功执行的指令累计计数 */
} actuator_display_status_t;

/**
 * @brief  执行器节点 OLED 显示页面枚举
 */
typedef enum {
    ACTUATOR_PAGE_STATE = 0, /**< 各路执行器开关状态页（默认首页） */
    ACTUATOR_PAGE_LINK  = 1  /**< 执行端 LoRa 接收状态页 */
} actuator_display_page_t;

/**
 * @brief  刷新执行器节点 OLED 多页面显示，支持 KEY1 按键切页
 * @param[in] status    执行器状态结构体指针（可为 NULL）
 * @param[in] key_value 当前按键事件键值
 */
void display_actuator_update(const actuator_display_status_t *status, uint8_t key_value);

#endif /* APP_DISPLAY_ACTUATOR_H */
