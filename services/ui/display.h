/**
 * @file    display.h
 * @brief   多角色共用 OLED 显示基础能力、页面调度适配与通用传感正文渲染接口
 * @note    已与具体硬件输入（key.h）解耦，各端通过 display_nav_t 驱动翻页。
 */
#ifndef SERVICES_DISPLAY_H
#define SERVICES_DISPLAY_H

#include <stdint.h>
#include "delay.h"
#include "display_pager.h"
#include "oled.h"
#include "sensor_data.h"

#define TEMP_THRESHOLD        0.5f   /**< 温度变化超过 0.5℃ 才刷新 */
#define AIR_HUMI_THRESHOLD    2.0f   /**< 空气湿度变化超过 2%RH 才刷新 */
#define SOIL_HUMI_THRESHOLD   2.0f   /**< 土壤湿度变化超过 2% 才刷新 */
#define LIGHT_THRESHOLD       15.0f  /**< 光照变化超过 15 lux 才刷新 */
#define PH_THRESHOLD          0.1f   /**< pH 变化超过 0.1 才刷新 */
#define CO2_THRESHOLD         100.0f /**< CO2 变化超过 100 ppm 才刷新 */

#define DISPLAY_ERROR_HOLD_MS 1500U /**< 错误提示驻留时长（毫秒） */

#define DISPLAY_ROW_0 0U /**< 正文第 1 行槽位索引（y = 32） */
#define DISPLAY_ROW_1 1U /**< 正文第 2 行槽位索引（y = 46） */
#define DISPLAY_ROW_2 2U /**< 正文第 3 行槽位索引（y = 60） */

/**< 浮点绝对值差计算宏 */
#define ABS_DIFF(a, b) ((a) > (b) ? ((a) - (b)) : ((b) - (a)))

/* ==================== 共用基础显示控制 ==================== */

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

/**
 * @brief  检查错误横幅是否仍处于驻留期
 * @param[in] dismiss 非 0 时立即退出错误驻留（例如用户触发翻页动作）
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

/* ==================== 页面调度与统一排版助手 ==================== */

/**
 * @brief  以 OLED 默认渲染管线执行一次表驱动页面调度更新
 * @param[in,out] pager 角色页面调度器实例指针
 * @param[in]     ctx   角色业务上下文指针
 * @param[in]     nav   本次翻页导航动作（无动作/下一页/上一页）
 * @retval 1 本次已重绘并推送显存
 * @retval 0 本次未重绘
 */
uint8_t display_pager_run(display_pager_t *pager, const void *ctx, display_nav_t nav);

/**
 * @brief  清屏并绘制自定义文本标题栏与分隔线
 * @param[in] title_x 标题起始横坐标（像素）
 * @param[in] title   完整标题字符串指针
 */
void display_draw_header(int16_t title_x, const char *title);

/**
 * @brief  清屏并绘制带自动页码后缀（`<title> [x/N]`）的统一标题栏与分隔线
 * @param[in] title_x    标题起始横坐标（像素）
 * @param[in] title      页面短标题字符串指针
 * @param[in] page_index 当前页索引（从 0 开始）
 * @param[in] page_count 总页数（>= 1）
 */
void display_draw_page_header(int16_t title_x, const char *title,
                              uint8_t page_index, uint8_t page_count);

/**
 * @brief  在统一三行正文槽位（DISPLAY_ROW_0 ~ DISPLAY_ROW_2）格式化绘制单行文本
 * @param[in] row 行槽位索引（0：y=32，1：y=46，2：y=60）
 * @param[in] fmt printf 风格格式字符串
 */
void display_draw_row(uint8_t row, const char *fmt, ...);

/* ==================== 多角色共用传感器正文与阈值比较 ==================== */

/**
 * @brief  渲染环境数据正文（温度、光照强度、空气湿度；不含标题栏）
 * @param[in] data 传感器数据指针（传入 NULL 时显示 `N/A`）
 */
void display_render_env_body(const sensor_data_t *data);

/**
 * @brief  渲染土壤与气体正文（pH、CO2 浓度、土壤湿度；不含标题栏）
 * @param[in] data 传感器数据指针（传入 NULL 时显示 `N/A`）
 */
void display_render_soil_body(const sensor_data_t *data);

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
