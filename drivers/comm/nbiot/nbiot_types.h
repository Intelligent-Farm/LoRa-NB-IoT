/**
 * @file    nbiot_types.h
 * @brief   GA7 NB-IoT 模块公共类型、错误码与协议结构体定义（无硬件依赖）
 */
#ifndef DRIVERS_NBIOT_TYPES_H
#define DRIVERS_NBIOT_TYPES_H

#include <stddef.h>
#include <stdint.h>

/* ==================== 通用错误码 ==================== */

#define NBIOT_EOK     0U /**< 没有错误 */
#define NBIOT_ERROR   1U /**< 通用错误 */
#define NBIOT_TIMEOUT 2U /**< 超时错误 */
#define NBIOT_EINVAL  3U /**< 参数错误 */
#define NBIOT_EBUSY   4U /**< 忙错误 */

/* ==================== 打印错误码 ==================== */

#define NBIOT_PRINTF_OK            0U /**< 发送成功 */
#define NBIOT_PRINTF_ERR_FORMAT    1U /**< 格式化错误 */
#define NBIOT_PRINTF_ERR_TRUNCATED 2U /**< 输出被截断 */

/* ==================== 协议常量 ==================== */

#define NBIOT_TOPIC_MAX_LEN    64U  /**< MQTT 主题缓冲长度（含 `\0`） */
#define NBIOT_RECV_MSG_MAX_LEN 256U /**< MQTT 接收负载缓冲长度（含 `\0`） */

/* ==================== 基础枚举与结构体 ==================== */

/**
 * @brief  使能/禁用枚举
 */
typedef enum {
    NBIOT_DISABLE = 0x00, /**< 禁用 */
    NBIOT_ENABLE  = 0x01  /**< 使能 */
} nbiot_enable_t;

/**
 * @brief  信号质量结构体（`+CSQ` 响应）
 */
typedef struct
{
    int rssi; /**< 接收信号强度索引（0 ~ 31，99 表示未知） */
    int ber;  /**< 误码率索引（0 ~ 7，99 表示未知） */
} nbiot_csq_t;

/**
 * @brief  网络注册状态枚举（`+CREG` 响应）
 */
typedef enum {
    NBIOT_CREG_NOT_REGISTERED        = 0, /**< 未注册 */
    NBIOT_CREG_REGISTERED_HOME       = 1, /**< 已注册，归属网络 */
    NBIOT_CREG_SEARCHING             = 2, /**< 搜索中 */
    NBIOT_CREG_DENIED                = 3, /**< 注册被拒绝 */
    NBIOT_CREG_UNKNOWN               = 4, /**< 未知 */
    NBIOT_CREG_REGISTERED_ROAMING    = 5, /**< 已注册，漫游 */
    NBIOT_CREG_REGISTERED_HOME_NBIOT = 6  /**< 已注册，归属网络（NB-IoT 模式） */
} nbiot_creg_stat_t;

/**
 * @brief  网络时钟结构体（`+CCLK` 响应）
 */
typedef struct
{
    uint16_t year;            /**< 完整年份（如 2026） */
    uint8_t month;            /**< 月份（1 ~ 12） */
    uint8_t day;              /**< 日期（1 ~ 31） */
    uint8_t hour;             /**< 小时（0 ~ 23） */
    uint8_t minute;           /**< 分钟（0 ~ 59） */
    uint8_t second;           /**< 秒（0 ~ 59） */
    char tz_sign;             /**< 时区符号（`'+'` 或 `'-'`） */
    uint8_t tz_quarter_hours; /**< 时区偏移（以 15 分钟为单位，如 +32 表示 UTC+8） */
} nbiot_datetime_t;

/* ==================== MQTT 协议结构体 ==================== */

/**
 * @brief  MQTT 接收消息结构体（`+ECMTRECV` URC）
 */
typedef struct
{
    int socket_id;                        /**< MQTT 客户端 socket 编号 */
    int msgid;                            /**< MQTT 消息 ID */
    char topic[NBIOT_TOPIC_MAX_LEN];      /**< 接收到的主题名 */
    char payload[NBIOT_RECV_MSG_MAX_LEN]; /**< 接收到的消息负载正文 */
} nbiot_mqtt_recv_t;

/**
 * @brief  MQTT 打开结果结构体（`+ECMTOPEN` 响应）
 */
typedef struct
{
    int socket_id; /**< MQTT 客户端 socket 编号 */
    int result;    /**< 打开结果码（0 表示成功） */
} nbiot_mqtt_open_res_t;

/**
 * @brief  MQTT 连接结果结构体（`+ECMTCONN` 响应）
 */
typedef struct
{
    int socket_id;       /**< MQTT 客户端 socket 编号 */
    int result;          /**< 连接结果码（0 表示成功） */
    int connack;         /**< Broker 返回的 CONNACK 状态码（0 表示接受连接） */
    uint8_t has_connack; /**< 是否包含 connack 字段（1：包含，0：未包含） */
} nbiot_mqtt_conn_res_t;

/**
 * @brief  MQTT 订阅结果结构体（`+ECMTSUB` 响应）
 */
typedef struct
{
    int socket_id;           /**< MQTT 客户端 socket 编号 */
    int msgid;               /**< 订阅消息 ID */
    int result;              /**< 订阅结果码（0 表示成功） */
    int granted_qos;         /**< Broker 协商授予的 QoS 等级（0 ~ 2） */
    uint8_t has_granted_qos; /**< 是否包含 granted_qos 字段（1：包含，0：未包含） */
} nbiot_mqtt_sub_res_t;

/**
 * @brief  MQTT 发布结果结构体（`+ECMTPUB` 响应）
 */
typedef struct
{
    int socket_id; /**< MQTT 客户端 socket 编号 */
    int msgid;     /**< 发布消息 ID */
    int result;    /**< 发布结果码（0 表示成功） */
} nbiot_mqtt_pub_res_t;

/**
 * @brief  MQTT 链路状态上报结构体（`+ECMTSTAT` URC）
 */
typedef struct
{
    int socket_id; /**< MQTT 客户端 socket 编号 */
    int err_code;  /**< 链路状态/错误码 */
} nbiot_mqtt_stat_t;

#endif /* DRIVERS_NBIOT_TYPES_H */
