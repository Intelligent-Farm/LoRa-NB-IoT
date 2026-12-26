/**
 * @file    oled_font.h
 * @brief   OLED 字体与设备句柄结构体类型定义
 */
#ifndef _OLED_FONT_H_
#define _OLED_FONT_H_

#include <stdint.h>

/**
 * @brief  OLED 硬件初始化配置结构体
 */
typedef struct
{
    int (*i2c_write_cb)(uint8_t addr, const uint8_t *pdata, uint16_t size); /**< I2C 写数据回调函数指针 */
} OLED_InitTypeDef;

/**
 * @brief  单个 BDF 字形度量与点阵描述结构体
 */
typedef struct
{
    const char *Name;      /**< 字形名称 */
    uint32_t Encoding;     /**< Unicode 编码 */

    uint16_t Swx0;         /**< 书写模式 0 可伸缩宽度 */
    uint16_t Swy0;         /**< 书写模式 0 可伸缩高度 */
    uint16_t Dwx0;         /**< 书写模式 0 设备宽度 */
    uint16_t Dwy0;         /**< 书写模式 0 设备高度 */

    uint16_t Swx1;         /**< 书写模式 1 可伸缩宽度 */
    uint16_t Swy1;         /**< 书写模式 1 可伸缩高度 */
    uint16_t Dwx1;         /**< 书写模式 1 设备宽度 */
    uint16_t Dwy1;         /**< 书写模式 1 设备高度 */

    uint16_t VVectorXoff;  /**< 原点 0 到原点 1 的向量横坐标 */
    uint16_t VVectorYoff;  /**< 原点 0 到原点 1 的向量纵坐标 */

    uint16_t BBw;          /**< 字形位图区域宽度（像素） */
    uint16_t BBh;          /**< 字形位图区域高度（像素） */
    int16_t BBxoff0x;      /**< 位图左下角相对基线的横偏移 */
    int16_t BByoff0y;      /**< 位图左下角相对基线的纵偏移 */

    const uint16_t nBytes; /**< 位图数据字节数 */
    const uint8_t *Bitmap; /**< 字形单色点阵数据指针 */
} Glyph_TypeDef;

/**
 * @brief  BDF 点阵字体集合描述结构体
 */
typedef struct
{
    const char *SpecVersion;     /**< BDF 规范版本号 */
    const char *FontName;        /**< 字体名称 */
    uint16_t ContentVersion;     /**< 字体内容版本号 */
    uint8_t MetricsSet;          /**< 书写方向（0：左到右，1：右到左，2：混合） */
    uint16_t FontSize;           /**< 字号高度（磅/像素） */
    uint16_t Xres;               /**< 横向分辨率（DPI） */
    uint16_t Yres;               /**< 纵向分辨率（DPI） */
    uint16_t FBBx;               /**< 字体全局最大边界框宽度 */
    uint16_t FBBy;               /**< 字体全局最大边界框高度 */
    int16_t FBBXoff;             /**< 字体全局最大边界框横偏移 */
    int16_t FBBYoff;             /**< 字体全局最大边界框纵偏移 */
    uint16_t nChars;             /**< 字体包含的字形总数 */
    const uint32_t *Map;         /**< Unicode 码点映射表指针 */
    const Glyph_TypeDef *Glyphs; /**< 字形数据数组指针 */
} Font_TypeDef;

/**
 * @brief  OLED 显示设备上下文句柄结构体
 */
typedef struct
{
    int (*i2c_write_cb)(uint8_t addr, const uint8_t *pdata, uint16_t size); /**< I2C 写数据回调函数指针 */

    uint8_t *pBuffer;         /**< 显存缓冲区起始指针（前 1 字节预留给控制字） */
    const Font_TypeDef *Font; /**< 当前使用的字体指针 */
    uint8_t PenColor;         /**< 当前画笔颜色 */
    uint8_t PenWidth;         /**< 当前画笔线宽（像素） */
    uint8_t Brush;            /**< 当前填充画刷颜色 */
    int16_t CursorX;          /**< 当前绘图光标横坐标 */
    int16_t CursorY;          /**< 当前绘图光标纵坐标 */
    uint16_t RefreshProgress; /**< 分段刷新进度索引（0 ~ 127） */

    int16_t ClipRegionX;      /**< 剪切区域左上角横坐标 */
    int16_t ClipRegionY;      /**< 剪切区域左上角纵坐标 */
    uint16_t ClipRegionWidth; /**< 剪切区域宽度（0 表示禁用） */
    uint16_t ClipRegionHeight;/**< 剪切区域高度（0 表示禁用） */

    int16_t TextRegionX;      /**< 文本框左上角横坐标 */
    int16_t TextRegionY;      /**< 文本框左上角纵坐标 */
    uint16_t TextRegionWidth; /**< 文本框宽度（0 表示禁用） */
    uint16_t TextRegionHeight;/**< 文本框高度（0 表示禁用） */
} OLED_TypeDef;

/**
 * @brief  二维像素矩形区域结构体
 */
typedef struct
{
    int16_t X;       /**< 左上角横坐标 */
    int16_t Y;       /**< 左上角纵坐标 */
    uint16_t Width;  /**< 矩形宽度 */
    uint16_t Height; /**< 矩形高度 */
} Rect;

#endif
