/**
 * @file    oled.h
 * @brief   0.96 寸 SSD1306 OLED 显示屏图形绘制与字符渲染驱动接口
 */
#ifndef DRIVERS_OLED_H
#define DRIVERS_OLED_H

#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <math.h>
#include "stm32f10x.h"
#include "oled_font.h"
#include "delay.h"
#include "si2c.h"

#define OLED_SLAVE_ADDR             0x78

#define OLED_SCREEN_COLS            128 /* 屏幕列数（宽度） */
#define OLED_SCREEN_ROWS            64  /* 屏幕行数（高度） */
#define OLED_SCREEN_PAGES           8   /* 屏幕页数 */

#define SSD1306_CTRL_COMMAND        0x80 /* 单命令控制字节（Continuation bit=1, D/C=0） */
#define SSD1306_CTRL_COMMAND_STREAM 0x00 /* 命令流控制字节（Continuation bit=0, D/C=0） */
#define SSD1306_CTRL_DATA           0xc0 /* 单数据控制字节（Continuation bit=1, D/C=1） */
#define SSD1306_CTRL_DATA_STREAM    0x40 /* 数据流控制字节（Continuation bit=0, D/C=1） */

#define OLED_COLOR_TRANSPARENT      0x00 /* 透明颜色 */
#define OLED_COLOR_WHITE            0x01 /* 白色 */
#define OLED_COLOR_BLACK            0x02 /* 黑色 */

#define PEN_COLOR_TRANSPARENT       OLED_COLOR_TRANSPARENT /* 透明画笔 */
#define PEN_COLOR_WHITE             OLED_COLOR_WHITE       /* 白色画笔 */
#define PEN_COLOR_BLACK             OLED_COLOR_BLACK       /* 黑色画笔 */

#define BRUSH_TRANSPARENT           OLED_COLOR_TRANSPARENT /* 透明画刷 */
#define BRUSH_WHITE                 OLED_COLOR_WHITE       /* 白色画刷 */
#define BRUSH_BLACK                 OLED_COLOR_BLACK       /* 黑色画刷 */

extern const Font_TypeDef default_font; /**< 默认 8x8 点阵字体 */
extern OLED_TypeDef oled;               /**< 全局 OLED 设备实例 */

/**
 * @brief  初始化软件 I2C 并完成全局 OLED 显示器上电配置
 */
void oled_init(void);

/**
 * @brief  关闭 OLED 屏幕显示（发送 SSD1306 0xAE 命令）
 */
void oled_display_off(void);

/**
 * @brief  开启 OLED 屏幕显示（发送 SSD1306 0xAF 命令）
 */
void oled_display_on(void);

/**
 * @brief  在指定坐标绘制格式化字符串、立即刷新显存并延时
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      起始横坐标（像素）
 * @param[in]     y      起始纵坐标（像素）
 * @param[in]     xms    刷新后阻塞延时时长（单位：毫秒）
 * @param[in]     format printf 风格格式字符串
 * @param[in]     ...    可变参数列表
 */
void oled_show(OLED_TypeDef *oled, int16_t x, int16_t y, uint32_t xms, const char *format, ...);

/**
 * @brief  分配显存缓冲区并按 SSD1306 寄存器序列初始化 OLED 硬件
 * @param[in,out] oled             OLED 设备句柄
 * @param[in]     oled_init_struct 初始化配置结构体指针（提供 I2C 写回调）
 * @retval 0  初始化成功
 * @retval -1 I2C 命令发送失败
 * @retval -2 显存缓冲区动态分配失败
 */
int oled_hw_init(OLED_TypeDef *oled, OLED_InitTypeDef *oled_init_struct);

/**
 * @brief  清空 OLED 显存缓冲区（全置 0）
 * @param[in,out] oled OLED 设备句柄
 */
void oled_clear(OLED_TypeDef *oled);

/**
 * @brief  获取屏幕宽度
 * @param[in] oled OLED 设备句柄
 * @return 屏幕宽度（单位：像素）
 */
uint16_t oled_get_screen_width(OLED_TypeDef *oled);

/**
 * @brief  获取屏幕高度
 * @param[in] oled OLED 设备句柄
 * @return 屏幕高度（单位：像素）
 */
uint16_t oled_get_screen_height(OLED_TypeDef *oled);

/**
 * @brief  将整帧显存缓冲区一次性发送到 OLED 屏幕
 * @param[in] oled OLED 设备句柄
 * @retval 0  发送成功
 * @retval -1 I2C 通信失败
 */
int oled_send_buffer(OLED_TypeDef *oled);

/**
 * @brief  启动分段显存刷新（配置横向寻址与全屏范围，重置进度）
 * @param[in,out] oled OLED 设备句柄
 * @retval 0  启动成功
 * @retval -1 I2C 命令发送失败
 */
int oled_start_send_buffer(OLED_TypeDef *oled);

/**
 * @brief  发送下一段（8 字节）显存数据并更新刷新进度
 * @param[in,out] oled       OLED 设备句柄
 * @param[out]    p_more_out 输出剩余分段标志（0：本段为最后一段，1：仍有后续分段）
 * @retval 0  发送成功
 * @retval -1 当前刷新进度越界
 */
int oled_end_send_buffer(OLED_TypeDef *oled, uint8_t *p_more_out);

/**
 * @brief  设置绘图光标到指定坐标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    目标横坐标（像素）
 * @param[in]     y    目标纵坐标（像素）
 */
void oled_set_cursor(OLED_TypeDef *oled, int16_t x, int16_t y);

/**
 * @brief  设置绘图光标横坐标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    目标横坐标（像素）
 */
void oled_set_cursor_x(OLED_TypeDef *oled, int16_t x);

/**
 * @brief  设置绘图光标纵坐标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     y    目标纵坐标（像素）
 */
void oled_set_cursor_y(OLED_TypeDef *oled, int16_t y);

/**
 * @brief  按相对偏移量移动绘图光标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     dx   横向偏移量（像素）
 * @param[in]     dy   纵向偏移量（像素）
 */
void oled_move_cursor(OLED_TypeDef *oled, int16_t dx, int16_t dy);

/**
 * @brief  沿 X 轴相对移动绘图光标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     dx   横向偏移量（像素）
 */
void oled_move_cursor_x(OLED_TypeDef *oled, int16_t dx);

/**
 * @brief  沿 Y 轴相对移动绘图光标
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     dy   纵向偏移量（像素）
 */
void oled_move_cursor_y(OLED_TypeDef *oled, int16_t dy);

/**
 * @brief  读取当前绘图光标坐标
 * @param[in]  oled    OLED 设备句柄
 * @param[out] p_x_out 当前横坐标输出指针
 * @param[out] p_y_out 当前纵坐标输出指针
 */
void oled_get_cursor(OLED_TypeDef *oled, int16_t *p_x_out, int16_t *p_y_out);

/**
 * @brief  获取当前绘图光标横坐标
 * @param[in] oled OLED 设备句柄
 * @return 当前光标横坐标（像素）
 */
int16_t oled_get_cursor_x(OLED_TypeDef *oled);

/**
 * @brief  获取当前绘图光标纵坐标
 * @param[in] oled OLED 设备句柄
 * @return 当前光标纵坐标（像素）
 */
int16_t oled_get_cursor_y(OLED_TypeDef *oled);

/**
 * @brief  设置画笔颜色与线宽
 * @param[in,out] oled      OLED 设备句柄
 * @param[in]     pen_color 画笔颜色（PEN_COLOR_TRANSPARENT / PEN_COLOR_WHITE / PEN_COLOR_BLACK）
 * @param[in]     width     画笔宽度（像素）
 */
void oled_set_pen(OLED_TypeDef *oled, uint8_t pen_color, uint8_t width);

/**
 * @brief  设置填充画刷颜色
 * @param[in,out] oled        OLED 设备句柄
 * @param[in]     brush_color 画刷颜色（BRUSH_TRANSPARENT / BRUSH_WHITE / BRUSH_BLACK）
 */
void oled_set_brush(OLED_TypeDef *oled, uint8_t brush_color);

/**
 * @brief  在当前光标位置绘制一个点
 * @param[in,out] oled OLED 设备句柄
 */
void oled_draw_dot(OLED_TypeDef *oled);

/**
 * @brief  以当前光标为起点绘制直线（光标位置不变）
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    线段终点横坐标（像素）
 * @param[in]     y    线段终点纵坐标（像素）
 */
void oled_draw_line(OLED_TypeDef *oled, int16_t x, int16_t y);

/**
 * @brief  以当前光标为起点绘制直线并将光标移至终点
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    线段终点横坐标（像素）
 * @param[in]     y    线段终点纵坐标（像素）
 */
void oled_line_to(OLED_TypeDef *oled, int16_t x, int16_t y);

/**
 * @brief  以当前光标为圆心绘制圆形（含边框与填充）
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     radius 圆半径（像素）
 */
void oled_draw_circle(OLED_TypeDef *oled, uint16_t radius);

/**
 * @brief  以当前光标为左上角绘制矩形（含边框与填充）
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     width  矩形宽度（像素）
 * @param[in]     height 矩形高度（像素）
 */
void oled_draw_rect(OLED_TypeDef *oled, uint16_t width, uint16_t height);

/**
 * @brief  以当前光标为左上角绘制单色位图
 * @param[in,out] oled     OLED 设备句柄
 * @param[in]     width    位图宽度（像素）
 * @param[in]     height   位图高度（像素）
 * @param[in]     p_bitmap 位图点阵指针（每字节表示横向 8 像素，行末不足 8 像素补 0）
 */
void oled_draw_bitmap(OLED_TypeDef *oled, uint16_t width, uint16_t height, const uint8_t *p_bitmap);

/**
 * @brief  从当前光标处绘制 UTF-8 编码字符串
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     str  待绘制字符串指针
 */
void oled_draw_string(OLED_TypeDef *oled, const char *str);

/**
 * @brief  从当前光标处绘制格式化字符串（内部缓冲最大 64 字节）
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     format printf 风格格式字符串
 * @param[in]     ...    可变参数列表
 */
void oled_printf(OLED_TypeDef *oled, const char *format, ...);

/**
 * @brief  启用文本框区域并将光标移至文本框首字符基线处
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      文本框左上角横坐标（像素）
 * @param[in]     y      文本框左上角纵坐标（像素）
 * @param[in]     width  文本框宽度（像素）
 * @param[in]     height 文本框高度（像素）
 */
void oled_start_text_region(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height);

/**
 * @brief  关闭当前文本框区域限制
 * @param[in,out] oled OLED 设备句柄
 */
void oled_stop_text_region(OLED_TypeDef *oled);

/**
 * @brief  设置文本渲染字体
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     font 字体结构指针（默认字体可传入 &default_font）
 */
void oled_set_font(OLED_TypeDef *oled, const Font_TypeDef *font);

/**
 * @brief  计算 UTF-8 字符串在当前字体下的渲染总宽度
 * @param[in] oled OLED 设备句柄
 * @param[in] str  待测量字符串指针
 * @return 字符串渲染宽度（单位：像素）
 */
uint16_t oled_get_str_width(OLED_TypeDef *oled, const char *str);

/**
 * @brief  获取当前字体的字号高度
 * @param[in] oled OLED 设备句柄
 * @return 字体最大高度（单位：像素）
 */
uint16_t oled_get_font_height(OLED_TypeDef *oled);

/**
 * @brief  开启矩形剪切区域（区域外像素不写入显存）
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      剪切区域左上角横坐标（像素）
 * @param[in]     y      剪切区域左上角纵坐标（像素）
 * @param[in]     width  剪切区域宽度（像素）
 * @param[in]     height 剪切区域高度（像素）
 */
void oled_start_clip_region(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height);

/**
 * @brief  关闭剪切区域限制
 * @param[in,out] oled OLED 设备句柄
 */
void oled_stop_clip_region(OLED_TypeDef *oled);

#endif /* DRIVERS_OLED_H */
