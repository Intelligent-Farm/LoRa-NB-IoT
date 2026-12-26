/**
 * @file    lora_transmission.h
 * @brief   LoRa 传输适配层接口（传感数据、下行控制与执行回执 ACK 收发）
 */
#ifndef SERVICES_LORA_TRANSMISSION_H
#define SERVICES_LORA_TRANSMISSION_H

#include "app_config.h"
#include "buzzer.h"
#include "delay.h"
#include "lora.h"
#include "oled.h"
#include "led.h"
#include "transmission_types.h"
#include "sensor_data.h"
#include "sensor_protocol.h"
#include "control_protocol.h"

/**
 * @brief  初始化 LoRa 模块并按 app_config.h 下发完整射频参数
 * @retval TRANS_OK    初始化与参数配置成功
 * @retval TRANS_ERROR 硬件握手或参数配置失败
 */
uint8_t transmission_lora_init(void);

/**
 * @brief  将传感器数据打包为 JSON 并通过 LoRa 发送
 * @param[in] data 待发送的传感器数据结构体指针
 * @retval TRANS_OK        发送成功
 * @retval TRANS_NO_DATA   数据指针为空或 `data_valid == 0`
 * @retval TRANS_BUSY      LoRa 模块正忙（AUX 高电平）
 * @retval TRANS_TRUNCATED 数据超长已截断发送
 * @retval TRANS_ERROR     JSON 编码或串口发送失败
 */
uint8_t transmission_lora_send(const sensor_data_t *data);

/**
 * @brief  从 LoRa 接收一帧传感器数据（仅提取传感 JSON，忽略 ACK 帧）
 * @param[out] out_data 传感器数据输出指针
 * @retval TRANS_RECV_OK          收到有效传感器数据帧
 * @retval TRANS_RECV_NO_DATA     无新帧、杂波或收到非传感 ACK 帧
 * @retval TRANS_RECV_PARSE_ERROR 输出指针为空或帧解析失败
 */
uint8_t transmission_lora_receive(sensor_data_t *out_data);

/**
 * @brief  网关侧统一接收 LoRa 上行帧（自动区分传感器数据帧与控制执行 ACK 回执帧）
 * @param[out] out_data 传感器数据输出指针（可为 NULL）
 * @param[out] out_ack  控制执行回执输出指针（可为 NULL）
 * @retval TRANS_RECV_OK          收到有效传感器数据帧
 * @retval TRANS_RECV_ACK         收到有效控制执行回执 ACK 帧
 * @retval TRANS_RECV_NO_DATA     无新帧或已过滤杂波
 * @retval TRANS_RECV_PARSE_ERROR 两个输出指针均为空，或收到 `'{'` 起始帧但无法解析
 */
uint8_t transmission_lora_receive_uplink(sensor_data_t *out_data, control_ack_t *out_ack);

/**
 * @brief  将下行控制指令打包为 JSON 并通过 LoRa 发送
 * @param[in] cmd 待发送的控制指令结构体指针
 * @retval TRANS_OK        发送成功
 * @retval TRANS_BUSY      LoRa 模块正忙
 * @retval TRANS_TRUNCATED 数据超长已截断发送
 * @retval TRANS_ERROR     编码或串口发送失败
 */
uint8_t transmission_lora_send_control(const control_cmd_t *cmd);

/**
 * @brief  从 LoRa 接收下行控制指令帧（自动过滤杂波与透明广播旁听到的 ACK 帧）
 * @param[out] out_cmd 控制指令输出指针
 * @retval TRANS_RECV_OK          收到有效控制指令帧
 * @retval TRANS_RECV_NO_DATA     无新帧、杂波或旁听到的 ACK 帧
 * @retval TRANS_RECV_PARSE_ERROR 输出指针为空或控制 JSON 解析失败
 */
uint8_t transmission_lora_receive_control(control_cmd_t *out_cmd);

/**
 * @brief  将控制执行回执 ACK 打包为 JSON 并通过 LoRa 上报
 * @param[in] ack 待发送的执行回执结构体指针
 * @retval TRANS_OK        发送成功
 * @retval TRANS_BUSY      LoRa 模块正忙
 * @retval TRANS_TRUNCATED 数据超长已截断发送
 * @retval TRANS_ERROR     编码或串口发送失败
 */
uint8_t transmission_lora_send_control_ack(const control_ack_t *ack);

/**
 * @brief  等待模块当前输出结束（最多 50 ms）并清空 LoRa 串口接收缓冲
 */
void transmission_lora_flush_rx(void);

/**
 * @brief  查询 LoRa 模块当前是否处于空闲可发送状态
 * @retval 1 模块空闲就绪
 * @retval 0 模块忙
 */
uint8_t transmission_lora_is_ready(void);

#endif /* SERVICES_LORA_TRANSMISSION_H */
