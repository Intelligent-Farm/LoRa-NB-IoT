/**
 * @file    sensor_data.h
 * @brief   农业监测传感器数据统一结构体定义
 */
#ifndef SERVICES_SENSOR_DATA_H
#define SERVICES_SENSOR_DATA_H

#include <stdint.h>

/* ==================== 传感器通道健康位掩码定义 ==================== */

#define SENSOR_HEALTH_BH1750 (1U << 0) /**< bit0：BH1750 光照通道正常 */
#define SENSOR_HEALTH_SHT30  (1U << 1) /**< bit1：SHT30 空气温湿度通道正常 */
#define SENSOR_HEALTH_SH393  (1U << 2) /**< bit2：SH393 土壤湿度通道正常 */
#define SENSOR_HEALTH_JW01   (1U << 3) /**< bit3：JW01 二氧化碳通道正常 */
#define SENSOR_HEALTH_PH4052 (1U << 4) /**< bit4：PH4052 土壤 pH 通道正常 */
#define SENSOR_HEALTH_ALL    0x1FU     /**< 全部 5 路传感器均正常 */

/**
 * @brief  农业监测传感器统一数据包结构体
 */
typedef struct {
    float air_temp;      /**< 空气温度（℃） */
    float air_humi;      /**< 空气相对湿度（%RH） */
    float soil_humi;     /**< 土壤湿度（0.0 ~ 100.0 %） */
    float light;         /**< 光照强度（lux） */
    float ph;            /**< 土壤/水体 pH 值（0.00 ~ 14.00） */
    uint16_t co2;        /**< 二氧化碳浓度（ppm） */

    uint32_t timestamp;  /**< 采样或上报时间戳 */
    uint8_t data_valid;  /**< 数据有效性标志（1：有效，0：无效） */
    uint8_t health_mask; /**< 5 路传感器健康位掩码（按 SENSOR_HEALTH_* 定义，0x1F 表示全正常） */
} sensor_data_t;

#endif
