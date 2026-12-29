/**
 * @file    display_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）专属 OLED 显示实现
 */
#include "display_gateway.h"

static sensor_data_t s_last_data = {0};
static comm_status_t s_last_comm = {0};

static gateway_display_page_t s_last_page = GATEWAY_PAGE_ENV;
static gateway_display_page_t s_current_page = GATEWAY_PAGE_COMM;
static uint8_t s_first_call = 1U;

void display_gateway_update(const sensor_data_t *data, const comm_status_t *comm,
                            uint8_t key_value)
{
    uint8_t key_switched = 0U;
    uint8_t need_refresh = 0U;

    /* 按键切页可立即退出错误提示 */
    if (key_value == KEY1_PRES)
    {
        s_current_page = (gateway_display_page_t)((s_current_page + 1U) % 3U);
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
        case GATEWAY_PAGE_ENV:
            need_refresh = display_env_data_changed(data, &s_last_data);
            break;

        case GATEWAY_PAGE_SOIL:
            need_refresh = display_soil_data_changed(data, &s_last_data);
            break;

        case GATEWAY_PAGE_COMM:
            if (comm != NULL &&
                (comm->lora_ready != s_last_comm.lora_ready ||
                 comm->nbiot_connected != s_last_comm.nbiot_connected ||
                 comm->nbiot_rssi != s_last_comm.nbiot_rssi ||
                 comm->flash_ready != s_last_comm.flash_ready ||
                 comm->cached_count != s_last_comm.cached_count ||
                 comm->flash_jedec_id != s_last_comm.flash_jedec_id ||
                 comm->edge_active != s_last_comm.edge_active ||
                 comm->edge_rule_count != s_last_comm.edge_rule_count))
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
    if (comm != NULL)
    {
        s_last_comm = *comm;
    }
    s_last_page = s_current_page;

    switch (s_current_page)
    {
    case GATEWAY_PAGE_ENV:
        display_draw_env_page(data);
        break;

    case GATEWAY_PAGE_SOIL:
        display_draw_soil_page(data);
        break;

    case GATEWAY_PAGE_COMM:
        display_draw_header(16, "Gateway [3/3]");
        if (comm != NULL)
        {
            oled_set_cursor(&oled, 0, 28);
            if (comm->edge_active)
            {
                oled_printf(&oled, "LoRa:%s EDGE:ON", comm->lora_ready ? "OK" : "BS");
            }
            else if (comm->edge_rule_count > 0U)
            {
                oled_printf(&oled, "LoRa:%s Rule:%u",
                            comm->lora_ready ? "OK" : "BS",
                            (unsigned int)comm->edge_rule_count);
            }
            else
            {
                oled_printf(&oled, "LoRa: %s", comm->lora_ready ? "Ready" : "Busy");
            }
            oled_set_cursor(&oled, 0, 44);
            if (comm->nbiot_connected)
            {
                oled_printf(&oled, "NB: OK   CSQ:%d", (int)comm->nbiot_rssi);
            }
            else
            {
                oled_printf(&oled, "NB: Off  CSQ:%d", (int)comm->nbiot_rssi);
            }
            oled_set_cursor(&oled, 0, 60);
            if (comm->flash_ready)
            {
                oled_printf(&oled, "FL:OK Buf:%u", (unsigned int)comm->cached_count);
            }
            else
            {
                oled_printf(&oled, "FL:Err %06lX", (unsigned long)comm->flash_jedec_id);
            }
        }
        else
        {
            oled_set_cursor(&oled, 0, 36);
            oled_draw_string(&oled, "LoRa: ?");
            oled_set_cursor(&oled, 0, 58);
            oled_draw_string(&oled, "NB-IoT: ?");
        }
        break;

    default:
        break;
    }

    oled_send_buffer(&oled);
}
