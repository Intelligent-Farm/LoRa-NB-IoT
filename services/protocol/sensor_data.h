/**
 * @file    sensor_data.h
 * @brief   农业监测传感器数据统一结构体定义
 */
#ifndef SERVICES_SENSOR_DATA_H
#define SERVICES_SENSOR_DATA_H

#include <stdint.h>

/**
 * @brief  农业监测传感器统一数据包结构体
 */
typedef struct {
    float air_temp;     /**< 空气温度（℃） */
    float air_humi;     /**< 空气相对湿度（%RH） */
    float soil_humi;    /**< 土壤湿度（0.0 ~ 100.0 %） */
    float light;        /**< 光照强度（lux） */
    float ph;           /**< 土壤/水体 pH 值（0.00 ~ 14.00） */
    uint16_t co2;       /**< 二氧化碳浓度（ppm） */

    uint32_t timestamp; /**< 采样或上报时间戳 */
    uint8_t data_valid; /**< 数据有效性标志（1：有效，0：无效） */
} sensor_data_t;

#endif
