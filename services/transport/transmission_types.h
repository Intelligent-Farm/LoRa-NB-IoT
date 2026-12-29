/**
 * @file    transmission_types.h
 * @brief   传输层通用返回状态码定义
 */
#ifndef SERVICES_TRANSMISSION_TYPES_H
#define SERVICES_TRANSMISSION_TYPES_H
#include <stdint.h>
/* ─── 发送状态码 ─── */
#define TRANS_OK        0 /**< 发送成功 */
#define TRANS_ERROR     1 /**< 发送失败（硬件或通信异常） */
#define TRANS_BUSY      2 /**< 模块正忙，稍后重试 */
#define TRANS_NO_DATA   3 /**< 无有效传感器数据可发送 */
#define TRANS_TRUNCATED 4 /**< 数据过长，已截断发送 */

/* ─── 接收状态码 ─── */
#define TRANS_RECV_OK          0 /**< 接收成功，数据有效 */
#define TRANS_RECV_NO_DATA     1 /**< 无新数据到达 */
#define TRANS_RECV_PARSE_ERROR 2 /**< 接收到数据但 JSON 解析失败 */
#define TRANS_RECV_ACK         3 /**< 接收到控制执行回执 ACK 帧 */
#define TRANS_RECV_RULES       4 /**< 接收到云端边缘联动规则同步帧 */

/**
 * @brief  网关通信链路综合状态结构体
 */
typedef struct {
    uint8_t lora_ready;      /**< LoRa 模块空闲可发送标志（1：就绪，0：忙） */
    uint8_t nbiot_connected; /**< NB-IoT MQTT 连接状态（1：已连接，0：未连接） */
    int8_t nbiot_rssi;       /**< NB-IoT 信号强度 CSQ 索引值（-1 表示无效） */
    uint8_t flash_ready;     /**< 外部 W25Q64 离线缓存就绪标志（1：正常，0：未接入或故障） */
    uint16_t cached_count;   /**< 外部 Flash 中待补传的离线记录条数 */
    uint32_t flash_jedec_id; /**< 最近一次自检读到的 W25Q64 24 位 JEDEC ID（异常诊断用） */
    uint8_t edge_active;     /**< 网关断网边缘联动激活标志（1：离线接管中，0：待机/在线由云端主导） */
    uint8_t edge_rule_count; /**< W25Q64/内存中已加载的有效边缘联动规则条数 */
} comm_status_t;

#endif // !SERVICES_TRANSMISSION_TYPES_H
