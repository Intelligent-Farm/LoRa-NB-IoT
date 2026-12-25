/**
 * @file    nbiot_protocol.h
 * @brief   GA7 NB-IoT AT 指令序列化与响应/URC 反序列化接口（纯协议层，无硬件依赖）
 */
#ifndef DRIVERS_NBIOT_PROTOCOL_H
#define DRIVERS_NBIOT_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>
#include "nbiot_types.h"

/* ==================== URC 扫描回调定义 ==================== */

/**
 * @brief   URC 扫描回调表（用于将协议解析与队列/全局状态解耦）
 */
typedef struct
{
    void (*on_mqtt_recv)(const nbiot_mqtt_recv_t *msg, void *ctx);
    void (*on_mqtt_recv_error)(void *ctx);
    void (*on_mqtt_stat)(const nbiot_mqtt_stat_t *stat, void *ctx);
} nbiot_urc_handlers_t;

/* ==================== AT 指令序列化（编码） ==================== */

/**
 * @brief   转义 JSON 字符串中的双引号与反斜杠，用于 AT 指令负载
 * @param   dst     - 输出缓冲区
 * @param   dst_len - 输出缓冲区容量（含 '\0'）
 * @param   src     - 原始字符串
 * @retval  >= 0 : 转义后长度；-1 : 参数非法或缓冲区不足
 */
int nbiot_proto_escape_json(char *dst, size_t dst_len, const char *src);

/**
 * @brief   构建回显配置指令（"ATE0" / "ATE1"）
 */
int nbiot_proto_build_echo(nbiot_enable_t enable, char *buf, size_t size);

/**
 * @brief   构建打开 MQTT TCP 连接指令（AT+ECMTOPEN）
 */
int nbiot_proto_build_mqtt_open(uint8_t socket_id, const char *host, uint16_t port,
                                char *buf, size_t size);

/**
 * @brief   构建 MQTT 登录连接指令（AT+ECMTCONN）
 */
int nbiot_proto_build_mqtt_connect(uint8_t socket_id, const char *clientid,
                                   const char *username, const char *password,
                                   char *buf, size_t size);

/**
 * @brief   构建 MQTT 主题订阅指令（AT+ECMTSUB）
 */
int nbiot_proto_build_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                                     const char *topic, uint8_t qos,
                                     char *buf, size_t size);

/**
 * @brief   构建 MQTT 文本负载发布指令（AT+ECMTPUB，负载带双引号）
 */
int nbiot_proto_build_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                                   uint8_t qos, uint8_t retain,
                                   const char *topic, const char *payload,
                                   char *buf, size_t size);

/**
 * @brief   构建 MQTT 十六进制负载发布指令（AT+ECMTPUB，负载不带双引号）
 */
int nbiot_proto_build_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                                       uint8_t qos, uint8_t retain,
                                       const char *topic, const char *payload_hex,
                                       char *buf, size_t size);

/**
 * @brief   构建关闭 MQTT 连接指令（AT+ECMTCLOSE）
 */
int nbiot_proto_build_mqtt_close(uint8_t socket_id, char *buf, size_t size);

/* ==================== AT 响应与 URC 反序列化（解码） ==================== */

/**
 * @brief   检测响应帧是否包含 "OK"
 */
int nbiot_proto_has_ok(const char *frame);

/**
 * @brief   检测响应帧是否包含 "ERROR"
 */
int nbiot_proto_has_error(const char *frame);

/**
 * @brief   检测响应帧是否包含指定应答子串
 */
int nbiot_proto_has_token(const char *frame, const char *token);

/**
 * @brief   解析 +CSQ 信号质量响应
 * @retval  1 - 解析成功；0 - 未匹配或格式非法
 */
int nbiot_proto_parse_csq(const char *frame, nbiot_csq_t *out_csq);

/**
 * @brief   解析 +CREG 网络注册状态响应
 * @retval  1 - 解析成功；0 - 未匹配或格式非法
 */
int nbiot_proto_parse_creg(const char *frame, nbiot_creg_stat_t *out_stat);

/**
 * @brief   解析 +CGATT 附着状态响应
 * @retval  1 - 解析成功；0 - 未匹配或格式非法
 */
int nbiot_proto_parse_cgatt(const char *frame, uint8_t *out_attached);

/**
 * @brief   解析 +CCLK 网络时钟响应（兼容带引号与不带引号格式，含日期合法性校验）
 * @retval  1 - 解析成功；0 - 未匹配或日期时间非法
 */
int nbiot_proto_parse_cclk(const char *frame, nbiot_datetime_t *out_dt);

/**
 * @brief   将已解析的日期时间结构体转换为 Unix 时间戳
 * @note    与既有逻辑一致，暂不扣除时区偏移（保持本地时间基准）
 * @retval  1 - 转换成功；0 - 参数非法
 */
int nbiot_proto_datetime_to_unix(const nbiot_datetime_t *dt, uint32_t *out_timestamp);

/**
 * @brief   解析 +ECMTOPEN 响应（匹配帧内首条有效记录）
 */
int nbiot_proto_parse_mqtt_open(const char *frame, nbiot_mqtt_open_res_t *out_res);

/**
 * @brief   按 socket_id 扫描帧内所有 +ECMTOPEN 行，查找目标连接打开结果
 */
int nbiot_proto_find_mqtt_open(const char *frame, uint8_t socket_id,
                               nbiot_mqtt_open_res_t *out_res);

/**
 * @brief   解析 +ECMTCONN 响应（匹配帧内首条有效记录）
 */
int nbiot_proto_parse_mqtt_connect(const char *frame, nbiot_mqtt_conn_res_t *out_res);

/**
 * @brief   按 socket_id 扫描帧内所有 +ECMTCONN 行，查找目标登录结果
 */
int nbiot_proto_find_mqtt_connect(const char *frame, uint8_t socket_id,
                                  nbiot_mqtt_conn_res_t *out_res);

/**
 * @brief   解析 +ECMTSUB 响应（匹配帧内首条有效记录）
 */
int nbiot_proto_parse_mqtt_subscribe(const char *frame, nbiot_mqtt_sub_res_t *out_res);

/**
 * @brief   按 socket_id 与 msgid 扫描帧内所有 +ECMTSUB 行，查找目标订阅结果
 */
int nbiot_proto_find_mqtt_subscribe(const char *frame, uint8_t socket_id, uint16_t msgid,
                                    nbiot_mqtt_sub_res_t *out_res);

/**
 * @brief   解析 +ECMTPUB 响应（匹配帧内首条有效记录）
 */
int nbiot_proto_parse_mqtt_publish(const char *frame, nbiot_mqtt_pub_res_t *out_res);

/**
 * @brief   按 socket_id 与 msgid 扫描帧内所有 +ECMTPUB 行，查找目标发布结果
 */
int nbiot_proto_find_mqtt_publish(const char *frame, uint8_t socket_id, uint16_t msgid,
                                  nbiot_mqtt_pub_res_t *out_res);

/**
 * @brief   解析单行 +ECMTRECV 推送消息
 * @retval  NBIOT_EOK   - 解析成功
 *          NBIOT_ERROR - 格式非法或负载超长
 */
uint8_t nbiot_proto_parse_mqtt_recv_line(const char *line, nbiot_mqtt_recv_t *out_recv);

/**
 * @brief   解析单行 +ECMTSTAT 链路状态推送
 * @retval  1 - 解析成功；0 - 未匹配或格式非法
 */
int nbiot_proto_parse_mqtt_stat_line(const char *line, nbiot_mqtt_stat_t *out_stat);

/**
 * @brief   逐行扫描整帧中的异步 URC（+ECMTRECV / +ECMTSTAT）并分派回调
 * @param   frame    - 待扫描的完整接收帧
 * @param   handlers - URC 回调表
 * @param   ctx      - 回调上下文指针
 */
void nbiot_proto_scan_urc(const char *frame, const nbiot_urc_handlers_t *handlers, void *ctx);

#endif /* DRIVERS_NBIOT_PROTOCOL_H */
