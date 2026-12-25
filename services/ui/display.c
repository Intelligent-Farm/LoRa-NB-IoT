/**
 * @file    display.c
 * @brief   多角色共用 OLED 显示基础能力实现（不包含任何单一角色专属状态）
 */
#include "display.h"

static uint8_t s_force_refresh = 0U;
static uint8_t s_error_active = 0U;
static uint32_t s_error_since_ms = 0U;

/**
 * @brief   清空 OLED 显存并设置默认白色画笔与透明画刷
 */
void display_init(void)
{
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT);
}

/**
 * @brief   显示错误横幅并启动定时驻留（期满后自动恢复正常页面）
 * @param   msg : 错误提示文本
 */
void display_error(const char *msg)
{
    display_init();
    oled_set_cursor(&oled, 0, 40);
    oled_draw_string(&oled, msg);
    oled_send_buffer(&oled);
    s_error_active = 1U;
    s_error_since_ms = get_ms();
}

/**
 * @brief   清屏并清除错误驻留状态，同时请求下次强制重绘
 */
void display_clear(void)
{
    oled_clear(&oled);
    s_error_active = 0U;
    s_force_refresh = 1U;
}

/**
 * @brief   请求下次刷新时强制重绘当前页面
 */
void display_force_refresh(void)
{
    s_error_active = 0U;
    s_force_refresh = 1U;
}

/**
 * @brief   检查错误横幅是否仍处于驻留期
 * @param   dismiss : 非 0 时立即退出错误驻留（例如用户按下切页键）
 * @retval  1 : 仍在驻留期，调用方应跳过本次常规刷新
 *          0 : 未在驻留期（或刚到期），可继续常规刷新
 */
uint8_t display_error_is_holding(uint8_t dismiss)
{
    if (dismiss != 0U)
    {
        s_error_active = 0U;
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

/**
 * @brief   取出并清零强制刷新标志
 * @retval  1 : 需要强制刷新；0 : 无需强制刷新
 */
uint8_t display_take_force_refresh(void)
{
    uint8_t pending = s_force_refresh;
    s_force_refresh = 0U;
    return pending;
}

/**
 * @brief   清屏并绘制统一页面标题栏与分隔线
 * @param   title_x : 标题起始 X 坐标
 * @param   title   : 标题字符串
 */
void display_draw_header(int16_t title_x, const char *title)
{
    display_init();
    oled_set_cursor(&oled, title_x, 10);
    oled_draw_string(&oled, title);
    oled_set_cursor(&oled, 0, 20);
    oled_draw_string(&oled, "==================");
}

/**
 * @brief   渲染环境数据页（温度 / 光照 / 空气湿度）
 * @param   data : 传感器数据指针（可为 NULL）
 */
void display_draw_env_page(const sensor_data_t *data)
{
    display_draw_header(20, "Ambient   [1/3]");
    if (data != NULL)
    {
        oled_set_cursor(&oled, 0, 32);
        oled_printf(&oled, "Temp: %.1f C", data->air_temp);
        oled_set_cursor(&oled, 0, 44);
        oled_printf(&oled, "Light: %.1f lux", data->light);
        oled_set_cursor(&oled, 0, 58);
        oled_printf(&oled, "AirHumi: %.1f %%RH", data->air_humi);
    }
    else
    {
        oled_set_cursor(&oled, 0, 32);
        oled_draw_string(&oled, "Temp: N/A");
        oled_set_cursor(&oled, 0, 44);
        oled_draw_string(&oled, "Light: N/A");
        oled_set_cursor(&oled, 0, 58);
        oled_draw_string(&oled, "AirHumi: N/A");
    }
}

/**
 * @brief   渲染土壤与气体页（pH / CO2 / 土壤湿度）
 * @param   data : 传感器数据指针（可为 NULL）
 */
void display_draw_soil_page(const sensor_data_t *data)
{
    display_draw_header(12, "Subsurface [2/3]");
    if (data != NULL)
    {
        oled_set_cursor(&oled, 0, 32);
        oled_printf(&oled, "PH: %.1f", data->ph);
        oled_set_cursor(&oled, 0, 44);
        oled_printf(&oled, "CO2: %hu ppm", data->co2);
        oled_set_cursor(&oled, 0, 58);
        oled_printf(&oled, "SoilHumi: %.1f %%", data->soil_humi);
    }
    else
    {
        oled_set_cursor(&oled, 0, 32);
        oled_draw_string(&oled, "PH  : N/A");
        oled_set_cursor(&oled, 0, 44);
        oled_draw_string(&oled, "CO2 : N/A");
        oled_set_cursor(&oled, 0, 58);
        oled_draw_string(&oled, "Soil: N/A");
    }
}

/**
 * @brief   判断环境页数据相对上次是否超过刷新阈值
 */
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

/**
 * @brief   判断土壤与气体页数据相对上次是否超过刷新阈值
 */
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
