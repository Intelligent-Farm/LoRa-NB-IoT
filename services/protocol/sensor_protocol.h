/**
 * @file    sensor_protocol.h
 * @brief   传感器数据 JSON 编解码接口
 */
#ifndef SERVICES_SENSOR_PROTOCOL_H
#define SERVICES_SENSOR_PROTOCOL_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "transmission_types.h"
#include "sensor_data.h"

/**
 * @brief  将传感器数据结构体序列化为紧凑 JSON 字符串
 * @param[in]  data 待序列化的传感器数据指针（要求 `data_valid != 0`）
 * @param[out] buf  JSON 输出缓冲区
 * @param[in]  size 输出缓冲区总容量（字节，含末尾 `\0`）
 * @return 写入的字符数（不含 `\0`，`>= 0`）；参数非法、数据无效或缓冲区不足时返回 -1
 */
int pack_json(const sensor_data_t *data, char *buf, uint16_t size);

/**
 * @brief  将传感器 JSON 字符串反序列化为结构体（成功时置位 `data_valid = 1`）
 * @param[in]  json     待解析的 JSON 字符串
 * @param[out] out_data 传感器数据输出结构体指针（失败时不修改）
 * @retval 1 解析成功
 * @retval 0 参数为空或 JSON 格式不匹配
 */
int unpack_json(const char *json, sensor_data_t *out_data);

#endif
