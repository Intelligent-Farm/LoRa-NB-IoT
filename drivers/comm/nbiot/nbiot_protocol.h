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
 * @brief  URC 扫描回调表（用于将协议解析与队列/全局状态解耦）
 */
typedef struct
{
    void (*on_mqtt_recv)(const nbiot_mqtt_recv_t *msg, void *ctx); /**< 收到有效 `+ECMTRECV` 下行消息时的回调 */
    void (*on_mqtt_recv_error)(void *ctx);                         /**< `+ECMTRECV` 解析失败或超长时的错误回调 */
    void (*on_mqtt_stat)(const nbiot_mqtt_stat_t *stat, void *ctx);/**< 收到 `+ECMTSTAT` 链路状态推送时的回调 */
} nbiot_urc_handlers_t;

/* ==================== AT 指令序列化（编码） ==================== */

/**
 * @brief  转义 JSON 字符串中的双引号与反斜杠，用于 AT 指令负载
 * @param[out] dst     转义结果输出缓冲区
 * @param[in]  dst_len 输出缓冲区总容量（字节，含末尾 `\0`）
 * @param[in]  src     原始待转义字符串
 * @return 转义后的字符串长度（不含 `\0`，`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_escape_json(char *dst, size_t dst_len, const char *src);

/**
 * @brief  构建指令回显配置命令（`"ATE0"` / `"ATE1"`）
 * @param[in]  enable 回显使能枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_echo(nbiot_enable_t enable, char *buf, size_t size);

/**
 * @brief  构建 MQTT 保活周期配置命令（`AT+ECMTCFG="keepalive",<socket_id>,<keepalive_s>`）
 * @param[in]  socket_id   MQTT 客户端 socket 编号
 * @param[in]  keepalive_s 保活周期（秒，合法范围 0 ~ 3600）
 * @param[out] buf         输出缓冲区
 * @param[in]  size        缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_keepalive(uint8_t socket_id, uint16_t keepalive_s,
                                     char *buf, size_t size);

/**
 * @brief  构建打开 MQTT TCP 连接指令（`AT+ECMTOPEN`）
 * @param[in]  socket_id MQTT 客户端 socket 编号
 * @param[in]  host      服务器主机名或 IP 地址
 * @param[in]  port      服务器端口号（非 0）
 * @param[out] buf       输出缓冲区
 * @param[in]  size      缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_open(uint8_t socket_id, const char *host, uint16_t port,
                                char *buf, size_t size);

/**
 * @brief  构建 MQTT 登录连接指令（`AT+ECMTCONN`）
 * @param[in]  socket_id MQTT 客户端 socket 编号
 * @param[in]  clientid  MQTT 客户端 ID（非空）
 * @param[in]  username  MQTT 认证用户名（可为空串，不可为 NULL）
 * @param[in]  password  MQTT 认证密码（可为空串，不可为 NULL）
 * @param[out] buf       输出缓冲区
 * @param[in]  size      缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_connect(uint8_t socket_id, const char *clientid,
                                   const char *username, const char *password,
                                   char *buf, size_t size);

/**
 * @brief  构建 MQTT 主题订阅指令（`AT+ECMTSUB`）
 * @param[in]  socket_id MQTT 客户端 socket 编号
 * @param[in]  msgid     消息 ID
 * @param[in]  topic     待订阅的 MQTT 主题（非空）
 * @param[in]  qos       订阅 QoS 等级（0 ~ 2）
 * @param[out] buf       输出缓冲区
 * @param[in]  size      缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                                     const char *topic, uint8_t qos,
                                     char *buf, size_t size);

/**
 * @brief  构建 MQTT 文本负载发布指令（`AT+ECMTPUB`，负载带双引号）
 * @param[in]  socket_id MQTT 客户端 socket 编号
 * @param[in]  msgid     消息 ID
 * @param[in]  qos       发布 QoS 等级（0 ~ 2）
 * @param[in]  retain    保留消息标志（0 或 1）
 * @param[in]  topic     发布主题（非空）
 * @param[in]  payload   文本负载字符串（不含 `\r`/`\n`）
 * @param[out] buf       输出缓冲区
 * @param[in]  size      缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                                   uint8_t qos, uint8_t retain,
                                   const char *topic, const char *payload,
                                   char *buf, size_t size);

/**
 * @brief  构建 MQTT 十六进制负载发布指令（`AT+ECMTPUB`，负载不带双引号）
 * @param[in]  socket_id   MQTT 客户端 socket 编号
 * @param[in]  msgid       消息 ID
 * @param[in]  qos         发布 QoS 等级（0 ~ 2）
 * @param[in]  retain      保留消息标志（0 或 1）
 * @param[in]  topic       发布主题（非空）
 * @param[in]  payload_hex 非空偶数长度十六进制负载字符串
 * @param[out] buf         输出缓冲区
 * @param[in]  size        缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                                       uint8_t qos, uint8_t retain,
                                       const char *topic, const char *payload_hex,
                                       char *buf, size_t size);

/**
 * @brief  构建关闭 MQTT 连接指令（`AT+ECMTCLOSE`）
 * @param[in]  socket_id MQTT 客户端 socket 编号
 * @param[out] buf       输出缓冲区
 * @param[in]  size      缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int nbiot_proto_build_mqtt_close(uint8_t socket_id, char *buf, size_t size);

/* ==================== AT 响应与 URC 反序列化（解码） ==================== */

/**
 * @brief  检测响应帧中是否存在独立的 `"OK"` 行
 * @param[in] frame 模块响应帧字符串
 * @retval 1 包含独立 `"OK"` 行
 * @retval 0 未包含或帧为空
 */
int nbiot_proto_has_ok(const char *frame);

/**
 * @brief  检测响应帧中是否存在独立错误应答行（`"ERROR"` / `"+CME ERROR:"` / `"+CMS ERROR:"`）
 * @param[in] frame 模块响应帧字符串
 * @retval 1 包含错误应答行
 * @retval 0 未包含或帧为空
 */
int nbiot_proto_has_error(const char *frame);

/**
 * @brief  检测响应帧（跳过异步 MQTT URC 行）是否包含指定应答标记
 * @param[in] frame 模块响应帧字符串
 * @param[in] token 待匹配应答标记（如 `"OK"`、`"READY"`）
 * @retval 1 匹配到目标标记
 * @retval 0 未匹配或参数非法
 */
int nbiot_proto_has_token(const char *frame, const char *token);

/**
 * @brief  解析 `+CSQ` 信号质量响应
 * @param[in]  frame   模块响应帧字符串
 * @param[out] out_csq 信号质量结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或字段值非法
 */
int nbiot_proto_parse_csq(const char *frame, nbiot_csq_t *out_csq);

/**
 * @brief  解析 `+CREG` 网络注册状态响应
 * @param[in]  frame    模块响应帧字符串
 * @param[out] out_stat 网络注册状态输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或格式非法
 */
int nbiot_proto_parse_creg(const char *frame, nbiot_creg_stat_t *out_stat);

/**
 * @brief  解析 `+CGATT` 附着状态响应
 * @param[in]  frame        模块响应帧字符串
 * @param[out] out_attached 附着状态输出指针（0：未附着，1：已附着）
 * @retval 1 解析成功
 * @retval 0 未匹配或格式非法
 */
int nbiot_proto_parse_cgatt(const char *frame, uint8_t *out_attached);

/**
 * @brief  解析 `+CCLK` 网络时钟响应（兼容带引号与不带引号格式，含日期合法性校验）
 * @param[in]  frame  模块响应帧字符串
 * @param[out] out_dt 日期时间结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或日期时间非法
 */
int nbiot_proto_parse_cclk(const char *frame, nbiot_datetime_t *out_dt);

/**
 * @brief  将已解析的日期时间结构体转换为 32 位 Unix 时间戳
 * @param[in]  dt            日期时间结构体指针
 * @param[out] out_timestamp Unix 时间戳输出指针（单位：秒）
 * @retval 1 转换成功
 * @retval 0 参数非法或超出 32 位时间戳范围
 * @note   与既有逻辑一致，暂不扣除时区偏移（保持本地时间基准）
 */
int nbiot_proto_datetime_to_unix(const nbiot_datetime_t *dt, uint32_t *out_timestamp);

/**
 * @brief  解析 `+ECMTOPEN` 响应（匹配帧内首条有效记录）
 * @param[in]  frame   模块响应帧字符串
 * @param[out] out_res 打开结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或参数为空
 */
int nbiot_proto_parse_mqtt_open(const char *frame, nbiot_mqtt_open_res_t *out_res);

/**
 * @brief  按 socket_id 扫描帧内所有 `+ECMTOPEN` 行并查找目标连接打开结果
 * @param[in]  frame     模块响应帧字符串
 * @param[in]  socket_id 目标 MQTT socket 编号
 * @param[out] out_res   打开结果结构体输出指针
 * @retval 1 找到匹配记录
 * @retval 0 未找到匹配记录或参数为空
 */
int nbiot_proto_find_mqtt_open(const char *frame, uint8_t socket_id,
                               nbiot_mqtt_open_res_t *out_res);

/**
 * @brief  解析 `+ECMTCONN` 响应（匹配帧内首条有效记录）
 * @param[in]  frame   模块响应帧字符串
 * @param[out] out_res 登录连接结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或参数为空
 */
int nbiot_proto_parse_mqtt_connect(const char *frame, nbiot_mqtt_conn_res_t *out_res);

/**
 * @brief  按 socket_id 扫描帧内所有 `+ECMTCONN` 行并查找目标登录结果
 * @param[in]  frame     模块响应帧字符串
 * @param[in]  socket_id 目标 MQTT socket 编号
 * @param[out] out_res   登录连接结果结构体输出指针
 * @retval 1 找到匹配记录
 * @retval 0 未找到匹配记录或参数为空
 */
int nbiot_proto_find_mqtt_connect(const char *frame, uint8_t socket_id,
                                  nbiot_mqtt_conn_res_t *out_res);

/**
 * @brief  解析 `+ECMTSUB` 响应（匹配帧内首条有效记录）
 * @param[in]  frame   模块响应帧字符串
 * @param[out] out_res 订阅结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或参数为空
 */
int nbiot_proto_parse_mqtt_subscribe(const char *frame, nbiot_mqtt_sub_res_t *out_res);

/**
 * @brief  按 socket_id 与 msgid 扫描帧内所有 `+ECMTSUB` 行并查找目标订阅结果
 * @param[in]  frame     模块响应帧字符串
 * @param[in]  socket_id 目标 MQTT socket 编号
 * @param[in]  msgid     目标消息 ID
 * @param[out] out_res   订阅结果结构体输出指针
 * @retval 1 找到匹配记录
 * @retval 0 未找到匹配记录或参数为空
 */
int nbiot_proto_find_mqtt_subscribe(const char *frame, uint8_t socket_id, uint16_t msgid,
                                    nbiot_mqtt_sub_res_t *out_res);

/**
 * @brief  解析 `+ECMTPUB` 响应（匹配帧内首条有效记录）
 * @param[in]  frame   模块响应帧字符串
 * @param[out] out_res 发布结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或参数为空
 */
int nbiot_proto_parse_mqtt_publish(const char *frame, nbiot_mqtt_pub_res_t *out_res);

/**
 * @brief  按 socket_id 与 msgid 扫描帧内所有 `+ECMTPUB` 行并查找目标发布结果
 * @param[in]  frame     模块响应帧字符串
 * @param[in]  socket_id 目标 MQTT socket 编号
 * @param[in]  msgid     目标消息 ID
 * @param[out] out_res   发布结果结构体输出指针
 * @retval 1 找到匹配记录
 * @retval 0 未找到匹配记录或参数为空
 */
int nbiot_proto_find_mqtt_publish(const char *frame, uint8_t socket_id, uint16_t msgid,
                                  nbiot_mqtt_pub_res_t *out_res);

/**
 * @brief  解析单行 `+ECMTRECV` 推送消息
 * @param[in]  line     以 `"+ECMTRECV:"` 开头的单行字符串
 * @param[out] out_recv 接收消息结构体输出指针
 * @retval NBIOT_EOK   解析成功
 * @retval NBIOT_ERROR 格式非法、参数为空或负载超长
 */
uint8_t nbiot_proto_parse_mqtt_recv_line(const char *line, nbiot_mqtt_recv_t *out_recv);

/**
 * @brief  解析单行 `+ECMTSTAT` 链路状态推送
 * @param[in]  line     以 `"+ECMTSTAT:"` 开头的单行字符串
 * @param[out] out_stat 链路状态结构体输出指针
 * @retval 1 解析成功
 * @retval 0 未匹配或格式非法
 */
int nbiot_proto_parse_mqtt_stat_line(const char *line, nbiot_mqtt_stat_t *out_stat);

/**
 * @brief  逐行扫描整帧中的异步 URC（`+ECMTRECV` / `+ECMTSTAT`）并分派回调
 * @param[in]     frame    待扫描的完整接收帧字符串
 * @param[in]     handlers URC 回调表指针
 * @param[in,out] ctx      透传给回调函数的上下文指针
 */
void nbiot_proto_scan_urc(const char *frame, const nbiot_urc_handlers_t *handlers, void *ctx);

#endif /* DRIVERS_NBIOT_PROTOCOL_H */
