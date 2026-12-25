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

#define ACQ_OK      0U /* 全部 5 路传感器采集成功 */
#define ACQ_ERROR   1U /* 全部 5 路传感器采集均失败 */
#define ACQ_NO_DATA 2U /* 尚无有效缓存数据 */
#define ACQ_PARTIAL 3U /* 部分传感器故障，其余健康通道已正常更新 */

/* ==================== 传感器健康位掩码 ==================== */

#define ACQ_SENSOR_BH1750 (1U << 0)
#define ACQ_SENSOR_SHT30  (1U << 1)
#define ACQ_SENSOR_SH393  (1U << 2)
#define ACQ_SENSOR_JW01   (1U << 3)
#define ACQ_SENSOR_PH4052 (1U << 4)
#define ACQ_SENSOR_ALL    0x1FU
#define ACQ_SENSOR_TOTAL  5U

/* ==================== 对外接口 ==================== */

void acquisition_init(void);
uint8_t acquisition_poll(void);
uint8_t acquisition_read(sensor_data_t *data);
uint8_t acquisition_get_health_mask(void);
uint8_t acquisition_get_healthy_count(void);

#endif /* APP_ACQUISITION_H */
