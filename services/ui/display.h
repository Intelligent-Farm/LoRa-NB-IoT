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

/**
 * @brief  清空 OLED 显存并设置默认白色画笔与透明画刷
 */
void display_init(void);

/**
 * @brief  显示错误横幅并启动定时驻留（期满后自动恢复正常页面）
 * @param[in] msg 错误提示文本字符串
 */
void display_error(const char *msg);

/**
 * @brief  清屏并清除错误驻留状态，同时请求下次强制重绘
 */
void display_clear(void);

/**
 * @brief  清除错误驻留状态并请求下次刷新时强制重绘当前页面
 */
void display_force_refresh(void);

/* 供各角色专属显示模块调用的错误驻留与强制刷新协调接口 */

/**
 * @brief  检查错误横幅是否仍处于驻留期
 * @param[in] dismiss 非 0 时立即退出错误驻留（例如用户按下切页键）
 * @retval 1 仍在驻留期，调用方应跳过本次常规刷新
 * @retval 0 未在驻留期（或刚到期），可继续常规刷新
 */
uint8_t display_error_is_holding(uint8_t dismiss);

/**
 * @brief  取出并清零强制刷新标志
 * @retval 1 需要强制刷新
 * @retval 0 无需强制刷新
 */
uint8_t display_take_force_refresh(void);

/* 供各角色专属显示模块复用的通用页面元素渲染 */

/**
 * @brief  清屏并绘制统一页面标题栏与分隔线
 * @param[in] title_x 标题起始横坐标（像素）
 * @param[in] title   标题字符串指针
 */
void display_draw_header(int16_t title_x, const char *title);

/**
 * @brief  渲染环境数据页（温度、光照强度、空气湿度）
 * @param[in] data 传感器数据指针（传入 NULL 时显示 `N/A`）
 */
void display_draw_env_page(const sensor_data_t *data);

/**
 * @brief  渲染土壤与气体页（pH、CO2 浓度、土壤湿度）
 * @param[in] data 传感器数据指针（传入 NULL 时显示 `N/A`）
 */
void display_draw_soil_page(const sensor_data_t *data);

/**
 * @brief  判断环境页传感器数据相对上次显示是否达到或超过刷新阈值
 * @param[in] cur  当前传感器数据指针
 * @param[in] prev 上次显示的传感器数据指针
 * @retval 1 达到或超过阈值，需要刷新
 * @retval 0 未达到阈值或任一指针为空
 */
uint8_t display_env_data_changed(const sensor_data_t *cur, const sensor_data_t *prev);

/**
 * @brief  判断土壤与气体页传感器数据相对上次显示是否达到或超过刷新阈值
 * @param[in] cur  当前传感器数据指针
 * @param[in] prev 上次显示的传感器数据指针
 * @retval 1 达到或超过阈值，需要刷新
 * @retval 0 未达到阈值或任一指针为空
 */
uint8_t display_soil_data_changed(const sensor_data_t *cur, const sensor_data_t *prev);

#endif /* SERVICES_DISPLAY_H */
