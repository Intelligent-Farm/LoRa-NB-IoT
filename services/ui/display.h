/**
 * @file    display.h
 * @brief   多角色共用 OLED 显示基础接口（清屏、错误横幅驻留与通用传感器页渲染）
 */
#ifndef SERVICES_DISPLAY_H
#define SERVICES_DISPLAY_H

#include <stdint.h>
#include "sensor_data.h"
#include "delay.h"
#include "oled.h"
#include "key.h"

#define TEMP_THRESHOLD        0.5f   /* 温度变化超过 0.5°C 才刷新 */
#define AIR_HUMI_THRESHOLD    2.0f   /* 空气湿度变化超过 2%RH 才刷新 */
#define SOIL_HUMI_THRESHOLD   2.0f   /* 土壤湿度变化超过 2% 才刷新 */
#define LIGHT_THRESHOLD       50.0f  /* 光照变化超过 50 lux 才刷新 */
#define PH_THRESHOLD          0.1f   /* pH 变化超过 0.1 才刷新 */
#define CO2_THRESHOLD         100.0f /* CO2 变化超过 100 ppm 才刷新 */

#define DISPLAY_ERROR_HOLD_MS 1500U /* 错误提示驻留时长 (ms) */

/* 浮点绝对值宏 */
#define ABS_DIFF(a, b) ((a) > (b) ? ((a) - (b)) : ((b) - (a)))

/* ── 共用基础接口 ── */
void display_init(void);
void display_error(const char *msg);
void display_clear(void);
void display_force_refresh(void);

/* 供各角色专属显示模块调用的错误驻留与强制刷新协调接口 */
uint8_t display_error_is_holding(uint8_t dismiss);
uint8_t display_take_force_refresh(void);

/* 供各角色专属显示模块复用的通用页面元素渲染 */
void display_draw_header(int16_t title_x, const char *title);
void display_draw_env_page(const sensor_data_t *data);
void display_draw_soil_page(const sensor_data_t *data);
uint8_t display_env_data_changed(const sensor_data_t *cur, const sensor_data_t *prev);
uint8_t display_soil_data_changed(const sensor_data_t *cur, const sensor_data_t *prev);

#endif /* SERVICES_DISPLAY_H */
