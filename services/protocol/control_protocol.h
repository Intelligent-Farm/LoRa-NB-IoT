/**
 * @file    control_protocol.h
 * @brief   云端下行控制指令与执行回执（ACK）JSON 编解码接口
 */
#ifndef CONTROL_PROTOCOL_H
#define CONTROL_PROTOCOL_H

#include <stddef.h>
#include "control_data.h"

#define CONTROL_JSON_MAX_LEN     63U
#define CONTROL_ACK_JSON_MAX_LEN 63U

/**
 * @brief  解析下行控制 JSON：`{"device":"fan","state":1}`
 * @param[in]  json    输入 JSON 字符串（无需 `\0` 结尾）
 * @param[in]  len     正文长度（不含 `\0`，最大 CONTROL_JSON_MAX_LEN）
 * @param[out] out_cmd 解析结果输出指针（失败时不修改）
 * @retval 1 解析成功
 * @retval 0 格式非法或字段超范围
 */
int control_protocol_parse(const char *json, size_t len, control_cmd_t *out_cmd);

/**
 * @brief  将控制指令编码为紧凑 JSON：`{"device":"fan","state":1}`
 * @param[in]  cmd      待编码控制指令结构体指针
 * @param[out] buffer   JSON 输出缓冲区
 * @param[in]  capacity 输出缓冲区总容量（字节，含末尾 `\0`）
 * @return 编码后的正文长度（不含 `\0`，`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int control_protocol_pack(const control_cmd_t *cmd, char *buffer, size_t capacity);

/**
 * @brief  解析执行回执 ACK JSON：`{"ack":1,"device":"fan","state":1,"ok":1}`
 * @param[in]  json    输入 JSON 字符串（无需 `\0` 结尾）
 * @param[in]  len     正文长度（不含 `\0`，最大 CONTROL_ACK_JSON_MAX_LEN）
 * @param[out] out_ack 回执解析结果输出指针（失败时不修改）
 * @retval 1 解析成功
 * @retval 0 非有效 ACK 帧
 */
int control_ack_parse(const char *json, size_t len, control_ack_t *out_ack);

/**
 * @brief  将执行回执编码为紧凑 JSON：`{"ack":1,"device":"fan","state":1,"ok":1}`
 * @param[in]  ack      待编码回执结构体指针
 * @param[out] buffer   JSON 输出缓冲区
 * @param[in]  capacity 输出缓冲区总容量（字节，含末尾 `\0`）
 * @return 编码后的正文长度（不含 `\0`，`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int control_ack_pack(const control_ack_t *ack, char *buffer, size_t capacity);

#endif /* CONTROL_PROTOCOL_H */
