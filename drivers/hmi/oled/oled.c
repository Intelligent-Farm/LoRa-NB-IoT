/**
 * @file    oled.c
 * @brief   0.96 寸 SSD1306 OLED 显示屏图形绘制与字符渲染驱动实现
 */
#include "oled.h"
#include "delay.h"
#include "iwdg.h"
#include "oled_default_font.h"

static int oled_send_command(OLED_TypeDef *oled, const uint8_t cmd, const uint8_t *arg, uint16_t size);
static int oled_send_data(OLED_TypeDef *oled, uint8_t *p_data, uint16_t size);
static void draw_circle_frame(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t radius);
static void fill_circle(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t radius);
static void draw_rect_frame(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height);
static void fill_rect(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height);
static int16_t unicode_to_glyph_idx(OLED_TypeDef *oled, uint32_t unicode);
static void draw_charator(OLED_TypeDef *oled, uint32_t unicode);
static void brush_dot(OLED_TypeDef *oled, int16_t x, int16_t y);
static void pen_dot(OLED_TypeDef *oled, int16_t x, int16_t y);
static void draw_bitmap_ex(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height, const uint8_t *p_bitmap);
static uint16_t get_glyph_width(OLED_TypeDef *oled, uint32_t unicode);

OLED_TypeDef oled;

int oled_hw_init(OLED_TypeDef *oled, OLED_InitTypeDef *oled_init_struct)
{
    oled->i2c_write_cb = oled_init_struct->i2c_write_cb;

    // 给缓冲区分配空间（支持失败重试时复用既有显存，避免重复 malloc 泄漏）
    if (oled->pBuffer == 0)
    {
        oled->pBuffer = (uint8_t *)malloc(OLED_SCREEN_COLS * OLED_SCREEN_PAGES * sizeof(uint8_t) + 1);
        if (oled->pBuffer == 0)
        {
            return -2;
        }
        oled->pBuffer++;
    }

    // 给缓冲区所有字节赋初值0
    memset(oled->pBuffer, 0, OLED_SCREEN_COLS * OLED_SCREEN_PAGES * sizeof(uint8_t));

    /* 先完成字体与画笔等内存默认字段初始化，保证无 OLED 裸板运行时绘制接口不会空指针解引用 */
    oled->PenWidth = 1;               // 默认线宽1
    oled->PenColor = PEN_COLOR_WHITE; // 默认白色画笔
    oled->Brush = BRUSH_TRANSPARENT;  // 默认透明画刷

    oled->CursorX = 0;
    oled->CursorY = 0; // 光标默认在屏幕的左上角

    oled->RefreshProgress = 0;

    oled->TextRegionX = 0; // 默认关闭文本框功能
    oled->TextRegionY = 0;
    oled->TextRegionWidth = 0;
    oled->TextRegionHeight = 0;

    oled->Font = &default_font; // 使用默认字体，8*8点阵字体

    uint8_t arg;

    if (oled_send_command(oled, 0xae, 0, 0))
        return -1; /* display off*/
    arg = 0x80;
    if (oled_send_command(oled, 0xd5, &arg, 1))
        return -1; /* clock divide ratio (0x00=1) and oscillator frequency (0x8) */
    arg = 0x3f;
    if (oled_send_command(oled, 0xa8, &arg, 1))
        return -1; /* multiplex ratio */
    arg = 0x00;
    if (oled_send_command(oled, 0xd3, &arg, 1))
        return -1; /* vertical shift */

    if (oled_send_command(oled, 0x40, 0, 0))
        return -1; /* set display start line to 0 */
    arg = 0x14;
    if (oled_send_command(oled, 0x8d, &arg, 1))
        return -1; /* [2] charge pump setting (p62): 0x014 enable, 0x010 disable, SSD1306 only, should be removed for SH1106 */
    arg = 0x00;
    if (oled_send_command(oled, 0x20, &arg, 1))
        return -1; /* horizontal addressing mode */

    if (oled_send_command(oled, 0xa1, 0, 0))
        return -1; /* segment remap a0/a1 */
    if (oled_send_command(oled, 0xc8, 0, 0))
        return -1; /* c0: scan dir normal, c8: reverse */

    arg = 0x12;
    if (oled_send_command(oled, 0xda, &arg, 1))
        return -1; /* com pin HW config, sequential com pin config (bit 4), disable left/right remap (bit 5) */
    arg = 0xcf;
    if (oled_send_command(oled, 0x81, &arg, 1))
        return -1; /* [2] set contrast control */
    arg = 0xf1;
    if (oled_send_command(oled, 0xd9, &arg, 1))
        return -1; /* [2] pre-charge period 0x022/f1*/
    arg = 0x20;
    if (oled_send_command(oled, 0xdb, &arg, 1))
        return -1; /* vcomh deselect level */

    // if vcomh is 0, then this will give the biggest range for contrast control issue #98
    // restored the old values for the noname constructor, because vcomh=0 will not work for all OLEDs, #116
    if (oled_send_command(oled, 0x2e, 0, 0))
        return -1; /* Deactivate scroll */
    if (oled_send_command(oled, 0xa4, 0, 0))
        return -1; /* output ram to display */
    if (oled_send_command(oled, 0xa6, 0, 0))
        return -1; /* none inverted normal display mode */

    if (oled_send_command(oled, 0xaf, 0, 0))
        return -1; /* display on*/

    return 0;
}

void oled_init(void)
{
    OLED_InitTypeDef oled_struct;
    uint8_t attempt;

    si2c_init();
    oled_struct.i2c_write_cb = si2c_write_bytes; // 回调函数

    /* 冷上电等待 3.3V 电源轨与 SSD1306 内部 RC 复位稳定，避免 STM32 抢跑导致黑屏 */
    delay_ms(120);
    iwdg_feed();

    for (attempt = 0U; attempt < 3U; attempt++)
    {
        if (oled_hw_init(&oled, &oled_struct) == 0)
        {
            break;
        }
        delay_ms(50);
        iwdg_feed();
    }
}

void oled_show(OLED_TypeDef *oled, int16_t x, int16_t y, uint32_t xms, const char *format, ...)
{
    oled_set_cursor(oled, x, y);
    char format_buffer[64];
    va_list argptr;
    __va_start(argptr, format);
    vsnprintf(format_buffer, sizeof(format_buffer), format, argptr);
    __va_end(argptr);
    oled_draw_string(oled, format_buffer);
    oled_send_buffer(oled);
    delay_ms(xms);
}

void oled_display_off(void)
{
    oled_send_command(&oled, 0xAE, 0, 0);
}

void oled_display_on(void)
{
    oled_send_command(&oled, 0xAF, 0, 0);
}

void oled_start_clip_region(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    oled->ClipRegionX = x;
    oled->ClipRegionY = y;
    oled->ClipRegionWidth = width;
    oled->ClipRegionHeight = height;
}

void oled_stop_clip_region(OLED_TypeDef *oled)
{
    oled->ClipRegionX = 0;
    oled->ClipRegionY = 0;
    oled->ClipRegionWidth = 0;
    oled->ClipRegionHeight = 0;
}

uint16_t oled_get_screen_width(OLED_TypeDef *oled)
{
    return OLED_SCREEN_COLS;
}

uint16_t oled_get_screen_height(OLED_TypeDef *oled)
{
    return OLED_SCREEN_ROWS;
}

void oled_clear(OLED_TypeDef *oled)
{
    memset(oled->pBuffer, 0, OLED_SCREEN_COLS * OLED_SCREEN_PAGES);
}

void oled_set_font(OLED_TypeDef *oled, const Font_TypeDef *font)
{
    oled->Font = font;
}

void oled_set_pen(OLED_TypeDef *oled, uint8_t pen_color, uint8_t width)
{
    oled->PenColor = pen_color;
    oled->PenWidth = width;
}

void oled_set_brush(OLED_TypeDef *oled, uint8_t brush_color)
{
    oled->Brush = brush_color;
}

void oled_set_cursor(OLED_TypeDef *oled, int16_t x, int16_t y)
{
    oled->CursorX = x;
    oled->CursorY = y;
}

void oled_set_cursor_x(OLED_TypeDef *oled, int16_t x)
{
    oled->CursorX = x;
}

void oled_set_cursor_y(OLED_TypeDef *oled, int16_t y)
{
    oled->CursorY = y;
}

void oled_move_cursor(OLED_TypeDef *oled, int16_t dx, int16_t dy)
{
    oled->CursorX += dx;
    oled->CursorY += dy;
}

void oled_move_cursor_x(OLED_TypeDef *oled, int16_t dx)
{
    oled->CursorX += dx;
}

void oled_move_cursor_y(OLED_TypeDef *oled, int16_t dy)
{
    oled->CursorY += dy;
}

void oled_get_cursor(OLED_TypeDef *oled, int16_t *p_x_out, int16_t *p_y_out)
{
    *p_x_out = oled->CursorX;
    *p_y_out = oled->CursorY;
}

int16_t oled_get_cursor_x(OLED_TypeDef *oled)
{
    return oled->CursorX;
}

int16_t oled_get_cursor_y(OLED_TypeDef *oled)
{
    return oled->CursorY;
}

#define min(x1, x2) ((x1) > (x2) ? (x2) : (x1))
#define max(x1, x2) ((x1) > (x2) ? (x1) : (x2))

/**
 * @brief  计算两个矩形的交集区域
 * @param[in] rect1 矩形 1
 * @param[in] rect2 矩形 2
 * @return 相交矩形；若不相交则返回全 0 矩形
 */
static Rect get_overlapped_rect(Rect rect1, Rect rect2)
{
    Rect ret = {0, 0, 0, 0};

    int16_t xl = max(rect1.X, rect2.X);
    int16_t xr = min(rect1.X + rect1.Width, rect2.X + rect2.Width);

    int16_t yt = max(rect1.Y, rect2.Y);
    int16_t yb = min(rect1.Y + rect1.Height, rect2.Y + rect2.Height);

    if (xl < xr && yt < yb)
    {
        ret.X = xl;
        ret.Y = yt;
        ret.Width = xr - xl;
        ret.Height = yb - yt;
    }

    return ret;
}

/**
 * @brief  查询指定 Unicode 字符在当前字体下的显示宽度
 * @param[in] oled    OLED 设备句柄
 * @param[in] unicode 字符的 Unicode 码点
 * @return 字符设备宽度（单位：像素）；未设置字体或字形缺失时返回 0
 */
static uint16_t get_glyph_width(OLED_TypeDef *oled, uint32_t unicode)
{
    if (oled->Font == NULL)
        return 0; // 未设置字体

    int16_t idx = unicode_to_glyph_idx(oled, unicode);

    if (idx < 0)
        return 0; // 未找到对应的字形

    return oled->Font->Glyphs[idx].Dwx0;
}

/**
 * @brief  在当前光标位置渲染单个 Unicode 字符并推进光标
 * @param[in,out] oled    OLED 设备句柄
 * @param[in]     unicode 字符的 Unicode 码点
 */
static void draw_charator(OLED_TypeDef *oled, uint32_t unicode)
{
    if (oled->Font == NULL)
        return; // 未设置字体

    int16_t idx = unicode_to_glyph_idx(oled, unicode);

    const Glyph_TypeDef *p_glyph = 0;

    if (idx >= 0)
    {
        p_glyph = &oled->Font->Glyphs[idx];
    }

    int16_t clip_region_x_cpy, clip_region_y_cpy, clip_region_width_cpy, clip_region_height_cpy;

    // 如果启用了文本框区域
    if (oled->TextRegionWidth != 0 && oled->TextRegionHeight != 0)
    {
        // 备份剪切区域
        clip_region_x_cpy = oled->ClipRegionX;
        clip_region_y_cpy = oled->ClipRegionY;
        clip_region_width_cpy = oled->ClipRegionWidth;
        clip_region_height_cpy = oled->ClipRegionHeight;

        // 将剪切区域设置到与文本框区域相交处

        if (oled->ClipRegionWidth != 0 && oled->ClipRegionHeight != 0)
        {
            Rect rect1 = {oled->TextRegionX, oled->TextRegionY, oled->TextRegionWidth, oled->TextRegionHeight};
            Rect rect2 = {oled->ClipRegionX, oled->ClipRegionY, oled->ClipRegionWidth, oled->ClipRegionHeight};
            Rect overlapped = get_overlapped_rect(rect1, rect2);

            oled->ClipRegionX = overlapped.X;
            oled->ClipRegionY = overlapped.Y;
            oled->ClipRegionWidth = overlapped.Width;
            oled->ClipRegionHeight = overlapped.Height;
        }
        else
        {
            oled->ClipRegionX = oled->TextRegionX;
            oled->ClipRegionY = oled->TextRegionY;
            oled->ClipRegionWidth = oled->TextRegionWidth;
            oled->ClipRegionHeight = oled->TextRegionHeight;
        }

        // 如果光标在文本框之外
        if (oled->CursorX < oled->TextRegionX || oled->CursorX >= oled->TextRegionX + oled->TextRegionWidth)
        {
            oled->CursorX = oled->TextRegionX; // 让光标回到起始点
        }

        if (p_glyph != 0)
        {
            // 如果下一个字符的宽度超过了文本框
            if (oled->CursorX + p_glyph->Dwx0 >= oled->TextRegionX + oled->TextRegionWidth)
            {
                oled->CursorX = oled->TextRegionX; // 让光标回到起始点
                oled->CursorY = oled->CursorY + oled->Font->FBBy + oled->Font->FBBYoff;
            }
        }

        // 如果为\r（回车）
        if (unicode == '\r')
        {
            oled->CursorX = oled->TextRegionX;
        }
        else if (unicode == '\n')
        {
            oled->CursorY = oled->CursorY + oled->Font->FBBy + oled->Font->FBBYoff;
        }
    }

    if (p_glyph != 0)
    {
        // 绘制背景
        fill_rect(oled, oled->CursorX, oled->CursorY - oled->Font->FBBYoff - oled->Font->FBBy, p_glyph->Dwx0, oled->Font->FBBy);

        // 绘制字形
        draw_bitmap_ex(oled, oled->CursorX + p_glyph->BBxoff0x, oled->CursorY - p_glyph->BByoff0y - p_glyph->BBh,
                       p_glyph->BBw, p_glyph->BBh, p_glyph->Bitmap);
    }

    // 如果启用了文本框区域
    if (oled->TextRegionWidth != 0 && oled->TextRegionHeight != 0)
    {
        // 恢复剪切区域
        oled->ClipRegionX = clip_region_x_cpy;
        oled->ClipRegionY = clip_region_y_cpy;
        oled->ClipRegionWidth = clip_region_width_cpy;
        oled->ClipRegionHeight = clip_region_height_cpy;
    }
    if (p_glyph != 0)
    {
        oled->CursorX += p_glyph->Dwx0;
    }
}

void oled_draw_string(OLED_TypeDef *oled, const char *str)
{
    // 注意这里使用的是UTF-8编码，因此先将其解析成Unicode
    uint16_t i;
    uint32_t unicode;
    uint8_t first, second, third, forth;

    i = 0;
    for (;;)
    {
        first = str[i++];
        if (first == '\0')
            break;

        if ((first & (1 << 7)) == 0) // 1字节
        {
            unicode = first;
            draw_charator(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5)) == (1 << 7 | 1 << 6)) // 2字
        {
            first = first & 0x1f;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            unicode = ((uint32_t)first << 6) | second;
            draw_charator(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4)) == (1 << 7 | 1 << 6 | 1 << 5)) // 3字节
        {
            first = first & 0x0f;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            third = str[i++];
            if (third == '\0' || ((third & (1 << 7 | 1 << 6)) != 0x80))
                break;
            third = third & 0x3f;

            unicode = ((uint32_t)first << 12) | ((uint32_t)second << 6) | third;
            draw_charator(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4 | 1 << 3)) == (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4)) // 4字节
        {
            first = first & 0x07;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            third = str[i++];
            if (third == '\0' || ((third & (1 << 7 | 1 << 6)) != 0x80))
                break;
            third = third & 0x3f;

            forth = str[i++];
            if (forth == '\0' || ((forth & (1 << 7 | 1 << 6)) != 0x80))
                break;
            forth = forth & 0x3f;

            unicode = ((uint32_t)first << 18) | ((uint32_t)second << 12) | ((uint32_t)third << 6) | forth;

            draw_charator(oled, unicode);
        }
    }
}

void oled_start_text_region(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    oled->TextRegionX = x;
    oled->TextRegionY = y;
    oled->TextRegionWidth = width;
    oled->TextRegionHeight = height;

    oled->CursorX = x;
    oled->CursorY = y + oled_get_font_height(oled);
}

void oled_stop_text_region(OLED_TypeDef *oled)
{
    oled->TextRegionX = 0;
    oled->TextRegionY = 0;
    oled->TextRegionWidth = 0;
    oled->TextRegionHeight = 0;
}

void oled_printf(OLED_TypeDef *oled, const char *format, ...)
{
    char format_buffer[64];

    va_list argptr;
    __va_start(argptr, format);
    vsnprintf(format_buffer, sizeof(format_buffer), format, argptr);
    __va_end(argptr);
    oled_draw_string(oled, format_buffer);
}

uint16_t oled_get_str_width(OLED_TypeDef *oled, const char *str)
{
    // 注意这里使用的是UTF-8编码，因此先将其解析成Unicode
    uint16_t i;
    uint32_t unicode;
    uint8_t first, second, third, forth;
    uint16_t ret = 0;

    i = 0;
    for (;;)
    {
        first = str[i++];
        if (first == '\0')
            break;

        if ((first & (1 << 7)) == 0) // 1字节
        {
            unicode = first;
            ret += get_glyph_width(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5)) == (1 << 7 | 1 << 6)) // 2字
        {
            first = first & 0x1f;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            unicode = ((uint32_t)first << 6) | second;
            ret += get_glyph_width(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4)) == (1 << 7 | 1 << 6 | 1 << 5)) // 3字节
        {
            first = first & 0x0f;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            third = str[i++];
            if (third == '\0' || ((third & (1 << 7 | 1 << 6)) != 0x80))
                break;
            third = third & 0x3f;

            unicode = ((uint32_t)first << 12) | ((uint32_t)second << 6) | third;
            ret += get_glyph_width(oled, unicode);
        }
        else if ((first & (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4 | 1 << 3)) == (1 << 7 | 1 << 6 | 1 << 5 | 1 << 4)) // 4字节
        {
            first = first & 0x07;

            second = str[i++];
            if (second == '\0' || ((second & (1 << 7 | 1 << 6)) != 0x80))
                break;
            second = second & 0x3f;

            third = str[i++];
            if (third == '\0' || ((third & (1 << 7 | 1 << 6)) != 0x80))
                break;
            third = third & 0x3f;

            forth = str[i++];
            if (forth == '\0' || ((forth & (1 << 7 | 1 << 6)) != 0x80))
                break;
            forth = forth & 0x3f;

            unicode = ((uint32_t)first << 18) | ((uint32_t)second << 12) | ((uint32_t)third << 6) | forth;

            ret += get_glyph_width(oled, unicode);
        }
    }

    return ret;
}

uint16_t oled_get_font_height(OLED_TypeDef *oled)
{
    return oled->Font->FontSize;
}

#define swap(x, y)       \
    do                   \
    {                    \
        (x) = (x) + (y); \
        (y) = (x) - (y); \
        (x) = (x) - (y); \
    } while (0)

void oled_draw_dot(OLED_TypeDef *oled)
{
    pen_dot(oled, oled->CursorX, oled->CursorY);
}

void oled_draw_line(OLED_TypeDef *oled, int16_t x, int16_t y)
{
    int16_t x0, y0;
    int16_t X0 = oled->CursorX;
    int16_t Y0 = oled->CursorY;
    int16_t X1 = x;
    int16_t Y1 = y;

    if (oled->PenColor == PEN_COLOR_TRANSPARENT)
        return; // 透明画笔不需要绘图

    if (X0 != X1)
    {
        if (X0 > X1)
        {
            swap(X0, X1);
            swap(Y0, Y1);
        }
        for (x0 = X0; x0 < X1; x0++)
        {
            if (x0 < 0 || x0 >= OLED_SCREEN_COLS)
                continue;
            y0 = (int16_t)round(1.0 * (Y1 - Y0) * (x0 - X0) / (X1 - X0) + Y0);
            if (y0 < 0 || y0 >= OLED_SCREEN_ROWS)
                continue;

            pen_dot(oled, x0, y0);
        }
    }
    if (Y0 != Y1)
    {
        if (Y0 > Y1)
        {
            swap(X0, X1);
            swap(Y0, Y1);
        }
        for (y0 = Y0; y0 < Y1; y0++)
        {
            if (y0 < 0 || y0 >= OLED_SCREEN_ROWS)
                continue;
            x0 = (int16_t)round(1.0 * (y0 - Y0) * (X1 - X0) / (Y1 - Y0) + X0);
            if (x0 < 0 || x0 >= OLED_SCREEN_COLS)
                continue;

            pen_dot(oled, x0, y0);
        }
    }
}

void oled_line_to(OLED_TypeDef *oled, int16_t x, int16_t y)
{
    oled_draw_line(oled, x, y);
    oled->CursorX = x;
    oled->CursorY = y;
}

/**
 * @brief  绘制空心圆边框
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      圆心横坐标（像素）
 * @param[in]     y      圆心纵坐标（像素）
 * @param[in]     radius 圆半径（像素）
 */
static void draw_circle_frame(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t radius)
{
    int16_t x0, y0, distance;

    if (oled->PenColor == PEN_COLOR_TRANSPARENT)
        return; // 透明画笔不需要绘图

    if (x - radius >= OLED_SCREEN_COLS || x + radius < 0)
        return; // 绘图区域超出缓冲区范围
    if (y - radius >= OLED_SCREEN_ROWS || y + radius < 0)
        return; // 绘图区域超出缓冲区范围

    for (x0 = x - radius; x0 <= x + radius; x0++)
    {
        if (x0 < 0 || x0 > OLED_SCREEN_COLS)
            continue; // x坐标超出缓冲区范围
        for (distance = 0; distance <= radius; distance++)
        {
            if ((x0 - x) * (x0 - x) + (distance + 1) * (distance + 1) > radius * radius) // x^2 + y ^ 2 > radius^2
            {
                if (y + distance < OLED_SCREEN_ROWS && x0 >= 0 && x0 < OLED_SCREEN_COLS)
                {
                    pen_dot(oled, x0, y + distance);
                }
                if (y - distance > 0 && x0 >= 0 && x0 < OLED_SCREEN_COLS)
                {
                    pen_dot(oled, x0, y - distance);
                }
                break;
            }
        }
    }

    for (y0 = y - radius; y0 <= y + radius; y0++)
    {
        if (y0 < 0 || y0 > OLED_SCREEN_ROWS)
            continue;
        for (distance = 0; distance <= radius; distance++)
        {
            if ((y0 - y) * (y0 - y) + (distance + 1) * (distance + 1) > radius * radius)
            {
                if (x + distance < OLED_SCREEN_COLS && y0 >= 0 && y0 < OLED_SCREEN_ROWS)
                {
                    pen_dot(oled, x + distance, y0);
                }
                if (x - distance > 0 && y0 >= 0 && y0 < OLED_SCREEN_ROWS)
                {
                    pen_dot(oled, x - distance, y0);
                }
                break;
            }
        }
    }
}

/**
 * @brief  使用当前画刷填充实心圆区域
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      圆心横坐标（像素）
 * @param[in]     y      圆心纵坐标（像素）
 * @param[in]     radius 圆半径（像素）
 */
static void fill_circle(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t radius)
{
    int16_t x0, distance;

    if (oled->Brush == BRUSH_TRANSPARENT)
        return; // 透明画刷不需要绘图

    if (x - radius >= OLED_SCREEN_COLS || x + radius < 0)
        return;
    if (y - radius >= OLED_SCREEN_ROWS || y + radius < 0)
        return;

    for (x0 = x - radius; x0 <= x + radius; x0++)
    {
        if (x0 < 0 || x0 > OLED_SCREEN_COLS)
            continue;
        for (distance = 0; distance <= radius; distance++)
        {
            if ((x0 - x) * (x0 - x) + distance * distance <= radius * radius)
            {
                if (y + distance < OLED_SCREEN_ROWS)
                {
                    brush_dot(oled, x0, y + distance);
                }
                if (y - distance > 0)
                {
                    brush_dot(oled, x0, y - distance);
                }
            }
            else
            {
                break;
            }
        }
    }
}

void oled_draw_circle(OLED_TypeDef *oled, uint16_t radius)
{
    int16_t x = oled->CursorX, y = oled->CursorY;

    if (oled->PenColor != PEN_COLOR_TRANSPARENT)
    {
        draw_circle_frame(oled, x, y, radius);
    }

    if (oled->Brush != BRUSH_TRANSPARENT)
    {
        fill_circle(oled, x, y, radius);
    }
}

/**
 * @brief  绘制空心矩形边框
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      左上角横坐标（像素）
 * @param[in]     y      左上角纵坐标（像素）
 * @param[in]     width  矩形宽度（像素）
 * @param[in]     height 矩形高度（像素）
 */
static void draw_rect_frame(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    int16_t x0, y0;

    if (oled->PenColor == PEN_COLOR_TRANSPARENT)
        return; // 透明画笔不需要绘图

    // 绘制左侧边
    x0 = x;
    if (x0 >= 0 && x0 < OLED_SCREEN_COLS)
    {
        for (y0 = max(0, y); y0 < y + height; y0++)
        {
            pen_dot(oled, x0, y0);
        }
    }

    // 绘制右侧边
    x0 = x + width - 1;
    if (width > 0 && x0 >= 0 && x0 < OLED_SCREEN_COLS)
    {
        for (y0 = max(0, y); y0 < y + height; y0++)
        {
            pen_dot(oled, x0, y0);
        }
    }

    // 绘制上边
    y0 = y;
    if (y0 >= 0 && y0 < OLED_SCREEN_ROWS)
    {
        for (x0 = max(0, x); x0 < x + width; x0++)
        {
            pen_dot(oled, x0, y0);
        }
    }

    // 绘制下边
    y0 = y + height - 1;
    if (y0 >= 0 && y0 < OLED_SCREEN_ROWS)
    {
        for (x0 = max(0, x); x0 < x + width; x0++)
        {
            pen_dot(oled, x0, y0);
        }
    }
}

/**
 * @brief  使用当前画刷填充实心矩形区域
 * @param[in,out] oled   OLED 设备句柄
 * @param[in]     x      左上角横坐标（像素）
 * @param[in]     y      左上角纵坐标（像素）
 * @param[in]     width  矩形宽度（像素）
 * @param[in]     height 矩形高度（像素）
 */
static void fill_rect(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height)
{
    if (oled->Brush == BRUSH_TRANSPARENT)
        return; // 透明画刷不需要绘图

    int16_t x0, y0;

    for (x0 = x; x0 < x + width; x0++)
    {
        for (y0 = y; y0 < y + height; y0++)
        {
            brush_dot(oled, x0, y0);
        }
    }
}

void oled_draw_rect(OLED_TypeDef *oled, uint16_t width, uint16_t height)
{
    if (oled->PenColor != PEN_COLOR_TRANSPARENT)
    {
        draw_rect_frame(oled, oled->CursorX, oled->CursorY, width, height);
    }
    if (oled->Brush != BRUSH_TRANSPARENT)
    {
        fill_rect(oled, oled->CursorX, oled->CursorY, width, height);
    }
}

int oled_start_send_buffer(OLED_TypeDef *oled)
{
    uint8_t arg[2];

    oled->RefreshProgress = 0;

    // 设置寻址模式为横向寻址模式
    arg[0] = 0x00;
    if (oled_send_command(oled, 0x20, arg, 1) != 0)
        return -1;

    // 设置列范围
    arg[0] = 0x00;
    arg[1] = 0x7f;
    if (oled_send_command(oled, 0x21, arg, 2) != 0)
        return -1;

    // 设置页范围
    arg[0] = 0x00;
    arg[1] = 0x07;
    if (oled_send_command(oled, 0x22, arg, 2) != 0)
        return -1;

    return 0;
}

int oled_end_send_buffer(OLED_TypeDef *oled, uint8_t *p_more_out)
{
    if (oled->RefreshProgress >= 127)
    {
        *p_more_out = 0;
    }
    else
    {
        *p_more_out = 1;
    }

    if (oled->RefreshProgress >= 128)
    {
        return -1;
    }

    // 更新显示数据
    oled_send_data(oled, &oled->pBuffer[oled->RefreshProgress * 8], 8);

    oled->RefreshProgress = (oled->RefreshProgress + 1) % 128;

    return 0;
}

int oled_send_buffer(OLED_TypeDef *oled)
{
    uint8_t arg[2];

    // 设置寻址模式为横向寻址模式
    arg[0] = 0x00;
    if (oled_send_command(oled, 0x20, arg, 1) != 0)
        return -1;

    // 设置列范围
    arg[0] = 0x00;
    arg[1] = 0x7f;
    if (oled_send_command(oled, 0x21, arg, 2))
        return -1;

    // 设置页范围
    arg[0] = 0x00;
    arg[1] = 0x07;
    if (oled_send_command(oled, 0x22, arg, 2))
        return -1;

    // 更新显示数据
    if (oled_send_data(oled, oled->pBuffer, OLED_SCREEN_COLS * OLED_SCREEN_PAGES) != 0)
    {
        return -1;
    }

    return 0;
}

/**
 * @brief  向 SSD1306 发送带可选参数的控制命令
 * @param[in] oled OLED 设备句柄
 * @param[in] cmd  命令字节
 * @param[in] arg  命令参数数组指针（无参数时可为 NULL）
 * @param[in] size 命令参数字节数
 * @retval 0  发送成功
 * @retval -1 I2C 写回调返回错误
 */
static int oled_send_command(OLED_TypeDef *oled, const uint8_t cmd, const uint8_t *arg, uint16_t size)
{
    uint8_t buf[8];
    uint8_t i;

    buf[0] = SSD1306_CTRL_COMMAND_STREAM;
    buf[1] = cmd;

    for (i = 0; i < size; i++)
    {
        buf[i + 2] = arg[i];
    }

    if (oled->i2c_write_cb(OLED_SLAVE_ADDR, buf, i + 2) != 0)
    {
        return -1; // 数据发送失败
    }

    return 0;
}

/**
 * @brief  向 SSD1306 发送连续显存数据流（借用 p_data[-1] 暂存控制字节）
 * @param[in]     oled   OLED 设备句柄
 * @param[in,out] p_data 显存数据起始指针（要求前 1 字节可写）
 * @param[in]     size   待发送数据字节数
 * @retval 0  发送成功
 * @retval -1 I2C 写回调返回错误
 */
static int oled_send_data(OLED_TypeDef *oled, uint8_t *p_data, uint16_t size)
{
    int ret = 0;

    uint8_t tmp = *(p_data - 1);
    *(p_data - 1) = SSD1306_CTRL_DATA_STREAM;

    if (oled->i2c_write_cb(OLED_SLAVE_ADDR, p_data - 1, size + 1) != 0)
    {
        ret = -1; // 数据发送失败
    }

    *(p_data - 1) = tmp;

    return ret;
}

/**
 * @brief  在指定坐标绘制单色位图
 * @param[in,out] oled     OLED 设备句柄
 * @param[in]     x        位图左上角横坐标（像素）
 * @param[in]     y        位图左上角纵坐标（像素）
 * @param[in]     width    位图宽度（像素）
 * @param[in]     height   位图高度（像素）
 * @param[in]     p_bitmap 位图点阵数据指针
 */
static void draw_bitmap_ex(OLED_TypeDef *oled, int16_t x, int16_t y, uint16_t width, uint16_t height, const uint8_t *p_bitmap)
{
    int16_t x0, y0;

    if (oled->Brush == BRUSH_TRANSPARENT && oled->PenColor == PEN_COLOR_TRANSPARENT)
        return; // 透明画刷不做任何操作

    uint16_t pen_width_cpy = oled->PenWidth;

    oled->PenWidth = 1;

    uint16_t n_bytes_per_row = (uint16_t)ceil(width / 8.0);

    for (x0 = 0; x0 < width; x0++)
    {
        for (y0 = 0; y0 < height; y0++)
        {
            // b0 b1 .. b7 b0 b1
            if ((p_bitmap[x0 / 8 + y0 * n_bytes_per_row] & (0x80 >> (x0 % 8))) != 0)
            {
                pen_dot(oled, x + x0, y + y0);
            }
            else
            {
                brush_dot(oled, x + x0, y + y0);
            }
        }
    }

    oled->PenWidth = pen_width_cpy;
}

void oled_draw_bitmap(OLED_TypeDef *oled, uint16_t width, uint16_t height, const uint8_t *p_bitmap)
{
    draw_bitmap_ex(oled, oled->CursorX, oled->CursorY, width, height, p_bitmap);
}

/**
 * @brief  根据 Unicode 码点在当前字体映射表中查找字形索引
 * @param[in] oled    OLED 设备句柄
 * @param[in] unicode 字符的 Unicode 编码
 * @return 查找成功返回字形数组下标（>= 0）；未找到或未设置字体返回 -1
 */
static int16_t unicode_to_glyph_idx(OLED_TypeDef *oled, uint32_t unicode)
{
    int16_t ret = -1;

    if (oled->Font == 0)
    {
        return -1;
    }

    uint32_t i;

    for (i = 0; i < oled->Font->nChars; i++)
    {
        if (oled->Font->Map[i] == unicode)
        {
            ret = i;
            break;
        }
    }

    return ret;
}

/**
 * @brief  使用当前画笔颜色与线宽在指定坐标绘制像素点块
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    中心横坐标（像素）
 * @param[in]     y    中心纵坐标（像素）
 */
static void pen_dot(OLED_TypeDef *oled, int16_t x, int16_t y)
{
    // 判断是否是透明画笔
    if (oled->PenColor == PEN_COLOR_TRANSPARENT)
    {
        return; // 透明画笔不需要绘图
    }

    if (oled->PenWidth == 0)
    {
        return;
    }

    uint16_t border_left, border_right, border_top, border_bottom;

    if (oled->PenWidth % 2)
    {
        border_left = border_right = border_top = border_bottom = oled->PenWidth / 2;
    }
    else
    {
        border_left = border_right = border_top = border_bottom = oled->PenWidth / 2;
        border_left--;
        border_top--;
    }

    // 绘图
    // 备份画刷
    uint8_t brush_cpy = oled->Brush;

    oled->Brush = oled->PenColor;

    int16_t i, j;

    for (i = x - border_left; i <= x + border_right; i++)
    {
        for (j = y - border_top; j <= y + border_bottom; j++)
        {
            brush_dot(oled, i, j);
        }
    }

    // 还原画刷
    oled->Brush = brush_cpy;
}

/**
 * @brief  使用当前画刷颜色向显存缓冲区写入单个像素（受屏幕边界与剪切区域约束）
 * @param[in,out] oled OLED 设备句柄
 * @param[in]     x    像素横坐标
 * @param[in]     y    像素纵坐标
 */
static void brush_dot(OLED_TypeDef *oled, int16_t x, int16_t y)
{
    // 判断是否是透明画笔
    if (oled->Brush == BRUSH_TRANSPARENT)
    {
        return; // 透明画笔不需要绘图
    }

    // 判断绘图点是否在屏幕外部
    if (x < 0 || x >= OLED_SCREEN_COLS)
    {
        return;
    }

    if (y < 0 || y >= OLED_SCREEN_ROWS)
    {
        return;
    }

    // 判断是否在绘图区域的外部
    if (oled->ClipRegionWidth != 0 && oled->ClipRegionHeight != 0)
    {
        if (x < oled->ClipRegionX || x >= oled->ClipRegionX + oled->ClipRegionWidth)
        {
            return;
        }
        if (y < oled->ClipRegionY || y >= oled->ClipRegionY + oled->ClipRegionHeight)
        {
            return;
        }
    }

    // 绘图
    if (oled->Brush == BRUSH_WHITE) // 点亮
    {
        oled->pBuffer[x + y / 8 * OLED_SCREEN_COLS] |= 1 << (y % 8);
    }
    else // 熄灭
    {
        oled->pBuffer[x + y / 8 * OLED_SCREEN_COLS] &= ~(1 << (y % 8));
    }
}
