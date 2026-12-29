/**
 * @file    display.c
 * @brief   多角色共用 OLED 显示基础能力、页面调度适配与通用传感正文实现
 */
#include "display.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

static const int16_t k_row_y[3] = {32, 46, 60}; /**< 正文 3 行标准纵坐标（像素） */

static uint8_t s_force_refresh = 0U;
static uint8_t s_error_active = 0U;
static uint32_t s_error_since_ms = 0U;

/**
 * @brief  将 OLED 显存缓冲推送至屏幕（供 display_pager_hooks_t 绑定）
 */
static void display_oled_flush(void)
{
    oled_send_buffer(&oled);
}

/** @brief OLED 硬件默认页面调度回调表 */
static const display_pager_hooks_t k_oled_pager_hooks = {
    display_error_is_holding,
    display_take_force_refresh,
    display_draw_page_header,
    display_oled_flush
};

void display_init(void)
{
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT);
}

void display_error(const char *msg)
{
    display_init();
    oled_set_cursor(&oled, 0, 40);
    oled_draw_string(&oled, msg);
    oled_send_buffer(&oled);
    s_error_active = 1U;
    s_error_since_ms = get_ms();
}

void display_clear(void)
{
    oled_clear(&oled);
    s_error_active = 0U;
    s_force_refresh = 1U;
}

void display_force_refresh(void)
{
    s_error_active = 0U;
    s_force_refresh = 1U;
}

uint8_t display_error_is_holding(uint8_t dismiss)
{
    if (dismiss != 0U)
    {
        if (s_error_active != 0U)
        {
            s_error_active = 0U;
            s_force_refresh = 1U;
        }
        return 0U;
    }

    if (s_error_active != 0U)
    {
        if ((get_ms() - s_error_since_ms) < DISPLAY_ERROR_HOLD_MS)
        {
            return 1U;
        }
        s_error_active = 0U;
        s_force_refresh = 1U;
    }

    return 0U;
}

uint8_t display_take_force_refresh(void)
{
    uint8_t pending = s_force_refresh;
    s_force_refresh = 0U;
    return pending;
}

uint8_t display_pager_run(display_pager_t *pager, const void *ctx, display_nav_t nav)
{
    return display_pager_update(pager, ctx, nav, &k_oled_pager_hooks);
}

void display_draw_header(int16_t title_x, const char *title)
{
    display_init();
    oled_set_cursor(&oled, title_x, 10);
    oled_draw_string(&oled, (title != NULL) ? title : "");
    oled_set_cursor(&oled, 0, 20);
    oled_draw_string(&oled, "==================");
}

void display_draw_page_header(int16_t title_x, const char *title,
                              uint8_t page_index, uint8_t page_count)
{
    char header_buf[24];
    const char *safe_title = (title != NULL) ? title : "";

    if (page_count > 1U)
    {
        (void)snprintf(header_buf, sizeof(header_buf), "%s [%u/%u]",
                       safe_title,
                       (unsigned int)(page_index + 1U),
                       (unsigned int)page_count);
    }
    else
    {
        (void)snprintf(header_buf, sizeof(header_buf), "%s", safe_title);
    }

    display_draw_header(title_x, header_buf);
}

void display_draw_row(uint8_t row, const char *fmt, ...)
{
    char line_buf[32];
    va_list args;

    if (row >= 3U || fmt == NULL)
    {
        return;
    }

    va_start(args, fmt);
    (void)vsnprintf(line_buf, sizeof(line_buf), fmt, args);
    va_end(args);

    oled_set_cursor(&oled, 0, k_row_y[row]);
    oled_draw_string(&oled, line_buf);
}

void display_render_env_body(const sensor_data_t *data)
{
    if (data != NULL)
    {
        display_draw_row(DISPLAY_ROW_0, "Temp: %.1f C", data->air_temp);
        display_draw_row(DISPLAY_ROW_1, "Light: %.1f lux", data->light);
        display_draw_row(DISPLAY_ROW_2, "AirHumi: %.1f %%RH", data->air_humi);
    }
    else
    {
        display_draw_row(DISPLAY_ROW_0, "Temp: N/A");
        display_draw_row(DISPLAY_ROW_1, "Light: N/A");
        display_draw_row(DISPLAY_ROW_2, "AirHumi: N/A");
    }
}

void display_render_soil_body(const sensor_data_t *data)
{
    if (data != NULL)
    {
        display_draw_row(DISPLAY_ROW_0, "PH: %.1f", data->ph);
        display_draw_row(DISPLAY_ROW_1, "CO2: %hu ppm", data->co2);
        display_draw_row(DISPLAY_ROW_2, "SoilHumi: %.1f %%", data->soil_humi);
    }
    else
    {
        display_draw_row(DISPLAY_ROW_0, "PH  : N/A");
        display_draw_row(DISPLAY_ROW_1, "CO2 : N/A");
        display_draw_row(DISPLAY_ROW_2, "Soil: N/A");
    }
}

uint8_t display_env_data_changed(const sensor_data_t *cur, const sensor_data_t *prev)
{
    if (cur == NULL || prev == NULL)
    {
        return 0U;
    }
    return (ABS_DIFF(cur->air_temp, prev->air_temp) >= TEMP_THRESHOLD ||
            ABS_DIFF(cur->air_humi, prev->air_humi) >= AIR_HUMI_THRESHOLD ||
            ABS_DIFF(cur->light, prev->light) >= LIGHT_THRESHOLD)
               ? 1U
               : 0U;
}

uint8_t display_soil_data_changed(const sensor_data_t *cur, const sensor_data_t *prev)
{
    if (cur == NULL || prev == NULL)
    {
        return 0U;
    }
    return (ABS_DIFF(cur->ph, prev->ph) >= PH_THRESHOLD ||
            ABS_DIFF(cur->co2, prev->co2) >= CO2_THRESHOLD ||
            ABS_DIFF(cur->soil_humi, prev->soil_humi) >= SOIL_HUMI_THRESHOLD)
               ? 1U
               : 0U;
}
