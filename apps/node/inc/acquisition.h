/**
 * @file    acquisition.h
 * @brief   采集节点五路传感器统一采集调度与单路容错接口
 */
#ifndef APP_ACQUISITION_H
#define APP_ACQUISITION_H

#include <stdint.h>
#include "delay.h"
#include "buzzer.h"
#include "oled.h"
#include "led.h"
#include "ph4052.h"
#include "bh1750.h"
#include "sht30.h"
#include "sh393.h"
#include "jw01.h"
#include "sensor_data.h"

/* ==================== 采集状态码 ==================== */

#define ACQ_OK      0U /**< 全部 5 路传感器采集成功 */
#define ACQ_ERROR   1U /**< 全部 5 路传感器采集均失败或参数非法 */
#define ACQ_NO_DATA 2U /**< 尚无有效缓存数据 */
#define ACQ_PARTIAL 3U /**< 部分传感器故障，其余健康通道已正常更新 */

/* ==================== 传感器健康位掩码 ==================== */

#define ACQ_SENSOR_BH1750 (1U << 0) /**< BH1750 光照通道位 */
#define ACQ_SENSOR_SHT30  (1U << 1) /**< SHT30 空气温湿度通道位 */
#define ACQ_SENSOR_SH393  (1U << 2) /**< SH393 土壤湿度通道位 */
#define ACQ_SENSOR_JW01   (1U << 3) /**< JW01 二氧化碳通道位 */
#define ACQ_SENSOR_PH4052 (1U << 4) /**< PH4052 土壤 pH 通道位 */
#define ACQ_SENSOR_ALL    0x1FU     /**< 全部 5 路传感器健康掩码 */
#define ACQ_SENSOR_TOTAL  5U        /**< 传感器总路数 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  依次初始化五路传感器（带 OLED 进度提示与单路故障容错）
 */
void acquisition_init(void);

/**
 * @brief  轮询采集五路传感器数据并更新内部缓存与健康位掩码
 * @retval ACQ_OK      全部 5 路传感器采集成功
 * @retval ACQ_PARTIAL 部分传感器故障，其余健康通道已正常更新
 * @retval ACQ_ERROR   全部 5 路传感器采集均失败
 */
uint8_t acquisition_poll(void);

/**
 * @brief  读取最近一次有效采集缓存的传感器数据
 * @param[out] data 传感器数据输出结构体指针
 * @retval ACQ_OK      读取成功
 * @retval ACQ_NO_DATA 尚无有效采集数据缓存
 * @retval ACQ_ERROR   输出指针为空
 */
uint8_t acquisition_read(sensor_data_t *data);

/**
 * @brief  获取当前传感器通道健康位掩码（按 ACQ_SENSOR_* 比特位定义）
 * @return 5 路传感器健康状态位掩码
 */
uint8_t acquisition_get_health_mask(void);

/**
 * @brief  统计当前健康传感器路数
 * @return 当前健康通道数量（0 ~ ACQ_SENSOR_TOTAL）
 */
uint8_t acquisition_get_healthy_count(void);

#endif /* APP_ACQUISITION_H */
