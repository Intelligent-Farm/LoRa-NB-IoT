/**
 * @file    nbiot_transmission.h
 * @brief   NB-IoT 传输适配层接口（MQTT 上行发布、控制订阅、ACK 回执上报与断线自动重连）
 */
#ifndef SERVICES_NBIOT_TRANSMISSION_H
#define SERVICES_NBIOT_TRANSMISSION_H

#include "app_config.h"
#include "buzzer.h"
#include "delay.h"
#include "nbiot.h"
#include "oled.h"
#include "led.h"
#include "transmission_types.h"
#include "sensor_data.h"
#include "sensor_protocol.h"
#include "control_protocol.h"

#define CONTROL_MQTT_TOPIC     APP_NBIOT_TOPIC_CONTROL
#define CONTROL_ACK_MQTT_TOPIC APP_NBIOT_TOPIC_CONTROL_ACK
#define RULES_MQTT_TOPIC       APP_NBIOT_TOPIC_RULES

/**
 * @brief  NB-IoT 链路连接状态与信号质量快照
 */
typedef struct
{
    uint8_t connected; /**< MQTT 连接状态（1：已连接，0：未连接） */
    int8_t csq;        /**< 信号强度 CSQ 索引值（-1 表示未获取或查询失败） */
} nbiot_status_t;

/**
 * @brief  初始化 NB-IoT 模块、等待网络附着并建立 MQTT 会话与控制主题订阅
 * @retval TRANS_OK    初始化并完成 MQTT 上线订阅
 * @retval TRANS_ERROR 硬件初始化、附着、连接或订阅失败
 */
uint8_t transmission_nbiot_init(void);

/**
 * @brief  维护 NB-IoT MQTT 连接（断线或连续发送失败达阈值时按冷却周期自动重连）
 * @retval TRANS_NO_DATA 当前在线且状态正常，无需重连
 * @retval TRANS_BUSY    处于重连冷却期，暂不动作
 * @retval TRANS_OK      本次重连成功
 * @retval TRANS_ERROR   本次重连失败
 */
uint8_t transmission_nbiot_maintain(void);

/**
 * @brief  将传感器数据打包为 JSON 并通过 NB-IoT 发布至 MQTT 采集主题
 * @param[in] data 待上报的传感器数据结构体指针
 * @retval TRANS_OK      发布成功
 * @retval TRANS_NO_DATA 数据指针为空或 `data_valid == 0`
 * @retval TRANS_BUSY    发送超时（递增失败计数）
 * @retval TRANS_ERROR   未连接、编码失败或发布返回错误
 */
uint8_t transmission_nbiot_send(const sensor_data_t *data);

/**
 * @brief  将控制执行回执 ACK 打包为 JSON 并通过 NB-IoT 发布至回执主题
 * @param[in] ack 待上报的执行回执结构体指针
 * @retval TRANS_OK    发布成功
 * @retval TRANS_BUSY  发送超时
 * @retval TRANS_ERROR 参数为空、未连接、编码失败或发布返回错误
 */
uint8_t transmission_nbiot_send_control_ack(const control_ack_t *ack);

/**
 * @brief  非阻塞检查并解析来自云端 MQTT 控制主题的下行控制指令
 * @param[out] out_cmd 控制指令输出指针
 * @retval TRANS_RECV_OK          收到并成功解析一条控制指令
 * @retval TRANS_RECV_NO_DATA     暂无新消息或非目标控制主题
 * @retval TRANS_RECV_PARSE_ERROR 输出指针为空或控制 JSON 解析失败
 */
uint8_t transmission_nbiot_receive_control(control_cmd_t *out_cmd);

/**
 * @brief  非阻塞统一接收云端 MQTT 下行消息（同时区分控制指令主题与边缘规则同步主题）
 * @param[out] out_cmd   控制指令输出指针（当返回 TRANS_RECV_OK 时有效）
 * @param[out] rules_buf 边缘规则 JSON 输出缓冲（当返回 TRANS_RECV_RULES 时有效，可为 NULL）
 * @param[in]  rules_cap rules_buf 缓冲区字节容量
 * @retval TRANS_RECV_OK          收到并成功解析一条单设备控制指令
 * @retval TRANS_RECV_RULES       收到一条云端边缘联动规则同步 JSON 负载
 * @retval TRANS_RECV_NO_DATA     暂无新消息或非目标下行主题
 * @retval TRANS_RECV_PARSE_ERROR 参数非法、缓冲不足或控制 JSON 解析失败
 */
uint8_t transmission_nbiot_receive_downlink(control_cmd_t *out_cmd, char *rules_buf, size_t rules_cap);

/**
 * @brief  获取 NB-IoT 在线状态与节流缓存的信号质量 CSQ
 * @return 包含连接标志与缓存 CSQ 值的 nbiot_status_t 结构体
 */
nbiot_status_t transmission_nbiot_get_status(void);

#endif /* SERVICES_NBIOT_TRANSMISSION_H */
