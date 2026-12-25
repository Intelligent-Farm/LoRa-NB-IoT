/**
 * @file    display_node.c
 * @brief   采集节点（DEVICE_NODE）专属 OLED 显示实现
 */
#include "display_node.h"

static sensor_data_t s_last_data = {0};
static node_display_status_t s_last_status = {0};

static node_display_page_t s_last_page = NODE_PAGE_LINK;
static node_display_page_t s_current_page = NODE_PAGE_ENV;
static uint8_t s_first_call = 1U;

/**
 * @brief   刷新采集节点 OLED 多页面显示（环境 / 土壤 / 节点 LoRa 状态）
 * @param   data      : 本地采集传感器数据指针（可为 NULL）
 * @param   status    : 节点运行与 LoRa 状态指针（可为 NULL）
 * @param   key_value : 当前按键事件
 */
void display_node_update(const sensor_data_t *data, const node_display_status_t *status,
                         uint8_t key_value)
{
    uint8_t key_switched = 0U;
    uint8_t need_refresh = 0U;

    /* 按键切页可立即退出错误提示 */
    if (key_value == KEY1_PRES)
    {
        s_current_page = (node_display_page_t)((s_current_page + 1U) % 3U);
        key_switched = 1U;
    }

    if (display_error_is_holding(key_switched))
    {
        return;
    }

    if (s_first_call || display_take_force_refresh() || s_current_page != s_last_page)
    {
        need_refresh = 1U;
        s_first_call = 0U;
    }
    else
    {
        switch (s_current_page)
        {
        case NODE_PAGE_ENV:
            need_refresh = display_env_data_changed(data, &s_last_data);
            break;

        case NODE_PAGE_SOIL:
            need_refresh = display_soil_data_changed(data, &s_last_data);
            break;

        case NODE_PAGE_LINK:
            if (status != NULL &&
                (status->lora_ready != s_last_status.lora_ready ||
                 status->sensor_valid != s_last_status.sensor_valid ||
                 status->sensor_healthy_cnt != s_last_status.sensor_healthy_cnt ||
                 status->tx_count != s_last_status.tx_count))
            {
                need_refresh = 1U;
            }
            break;

        default:
            break;
        }
    }

    if (!need_refresh)
    {
        return;
    }

    if (data != NULL)
    {
        s_last_data = *data;
    }
    if (status != NULL)
    {
        s_last_status = *status;
    }
    s_last_page = s_current_page;

    switch (s_current_page)
    {
    case NODE_PAGE_ENV:
        display_draw_env_page(data);
        break;

    case NODE_PAGE_SOIL:
        display_draw_soil_page(data);
        break;

    case NODE_PAGE_LINK:
        display_draw_header(12, "Node LoRa [3/3]");
        if (status != NULL)
        {
            oled_set_cursor(&oled, 0, 30);
            oled_printf(&oled, "LoRa: %s", status->lora_ready ? "Ready" : "Busy");
            oled_set_cursor(&oled, 0, 46);
            if (!status->sensor_valid || status->sensor_healthy_cnt == 0U)
            {
                oled_printf(&oled, "Sens: 0/5 Wait");
            }
            else if (status->sensor_healthy_cnt >= 5U)
            {
                oled_printf(&oled, "Sens: 5/5 OK");
            }
            else
            {
                oled_printf(&oled, "Sens: %u/5 !", (unsigned int)status->sensor_healthy_cnt);
            }
            oled_set_cursor(&oled, 0, 62);
            oled_printf(&oled, "TX OK: %lu", (unsigned long)status->tx_count);
        }
        else
        {
            oled_set_cursor(&oled, 0, 36);
            oled_draw_string(&oled, "LoRa: ?");
            oled_set_cursor(&oled, 0, 54);
            oled_draw_string(&oled, "Sensor: ?");
        }
        break;

    default:
        break;
    }

    oled_send_buffer(&oled);
}
