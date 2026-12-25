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

int pack_json(const sensor_data_t *data, char *buf, uint16_t size);
int unpack_json(const char *json, sensor_data_t *out_data);

#endif
