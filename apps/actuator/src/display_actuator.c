/**
 * @file    display_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）专属 OLED 显示骨架实现
 */
#include "display_actuator.h"
#include <string.h>

static actuator_display_status_t s_last_status = {0};
static actuator_display_page_t s_last_page = ACTUATOR_PAGE_LINK;
static actuator_display_page_t s_current_page = ACTUATOR_PAGE_STATE;
static uint8_t s_first_call = 1U;

/**
 * @brief   刷新执行器节点 OLED 多页面显示
 */
void display_actuator_update(const actuator_display_status_t *status, uint8_t key_value)
{
    uint8_t key_switched = 0U;
    uint8_t need_refresh = 0U;

    if (key_value == KEY1_PRES)
    {
        s_current_page = (actuator_display_page_t)((s_current_page + 1U) % 2U);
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
    else if (status != NULL && memcmp(status, &s_last_status, sizeof(s_last_status)) != 0)
    {
        need_refresh = 1U;
    }

    if (!need_refresh)
    {
        return;
    }

    if (status != NULL)
    {
        s_last_status = *status;
    }
    s_last_page = s_current_page;

    switch (s_current_page)
    {
        case ACTUATOR_PAGE_STATE:
            display_draw_header(12, "Actuator [1/2]");
            if (status != NULL)
            {
                oled_set_cursor(&oled, 0, 32);
                oled_printf(&oled, "Fan:%s Pump:%s",
                            status->fan_on ? "ON " : "OFF",
                            status->pump_on ? "ON" : "OFF");
                oled_set_cursor(&oled, 0, 46);
                oled_printf(&oled, "Lgt:%s Vlv:%s",
                            status->light_on ? "ON " : "OFF",
                            status->valve_on ? "ON" : "OFF");
                oled_set_cursor(&oled, 0, 60);
                oled_printf(&oled, "Relay: %s", status->relay_on ? "ON" : "OFF");
            }
            else
            {
                oled_set_cursor(&oled, 0, 40);
                oled_draw_string(&oled, "State: N/A");
            }
            break;

        case ACTUATOR_PAGE_LINK:
            display_draw_header(10, "Actu LoRa [2/2]");
            if (status != NULL)
            {
                oled_set_cursor(&oled, 0, 34);
                oled_printf(&oled, "LoRa: %s", status->lora_ready ? "Ready" : "Busy");
                oled_set_cursor(&oled, 0, 52);
                oled_printf(&oled, "Cmd RX: %lu", (unsigned long)status->cmd_count);
            }
            else
            {
                oled_set_cursor(&oled, 0, 40);
                oled_draw_string(&oled, "LoRa: ?");
            }
            break;

        default:
            break;
    }

    oled_send_buffer(&oled);
}
