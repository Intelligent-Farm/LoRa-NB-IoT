/**
 * @file    display_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）专属 OLED 表驱动多页显示实现
 */
#include "display_actuator.h"
#include <stddef.h>
#include <string.h>
#include "key.h"

static actuator_display_status_t s_last_status = {0}; /**< 上次已刷新的执行器状态快照 */
static display_pager_t s_actuator_pager;              /**< 执行器端页面调度器实例 */
static uint8_t s_pager_inited = 0U;                   /**< 调度器初始化标志 */

/**
 * @brief  判断执行器状态相对上次快照是否发生变化
 * @param[in] ctx 指向 actuator_display_status_t 的上下文指针
 * @retval 1 状态变化
 * @retval 0 无需刷新
 */
static uint8_t actuator_status_dirty(const void *ctx)
{
    const actuator_display_status_t *status = (const actuator_display_status_t *)ctx;
    if (status == NULL)
    {
        return 0U;
    }
    return (memcmp(status, &s_last_status, sizeof(s_last_status)) != 0) ? 1U : 0U;
}

/**
 * @brief  提交执行器状态快照
 * @param[in] ctx 指向 actuator_display_status_t 的上下文指针
 */
static void actuator_commit_status(const void *ctx)
{
    const actuator_display_status_t *status = (const actuator_display_status_t *)ctx;
    if (status != NULL)
    {
        s_last_status = *status;
    }
}

/**
 * @brief  渲染执行器 5 路开关与旋钮光标页正文
 * @param[in] ctx 指向 actuator_display_status_t 的上下文指针
 */
static void actuator_render_state(const void *ctx)
{
    const actuator_display_status_t *status = (const actuator_display_status_t *)ctx;

    if (status == NULL)
    {
        display_draw_row(DISPLAY_ROW_1, "State: N/A");
        return;
    }

    display_draw_row(DISPLAY_ROW_0, "%cFan:%s %cPmp:%s",
                     (status->selected_index == 0U) ? '>' : ' ',
                     status->fan_on ? "ON " : "OFF",
                     (status->selected_index == 1U) ? '>' : ' ',
                     status->pump_on ? "ON " : "OFF");
    display_draw_row(DISPLAY_ROW_1, "%cLgt:%s %cVlv:%s",
                     (status->selected_index == 2U) ? '>' : ' ',
                     status->light_on ? "ON " : "OFF",
                     (status->selected_index == 3U) ? '>' : ' ',
                     status->valve_on ? "ON " : "OFF");
    display_draw_row(DISPLAY_ROW_2, "%cRly:%s",
                     (status->selected_index == 4U) ? '>' : ' ',
                     status->relay_on ? "ON " : "OFF");
}

/**
 * @brief  渲染执行器 LoRa 接收状态与累计指令页正文
 * @param[in] ctx 指向 actuator_display_status_t 的上下文指针
 */
static void actuator_render_link(const void *ctx)
{
    const actuator_display_status_t *status = (const actuator_display_status_t *)ctx;

    if (status == NULL)
    {
        display_draw_row(DISPLAY_ROW_1, "LoRa: ?");
        return;
    }

    display_draw_row(DISPLAY_ROW_0, "LoRa: %s", status->lora_ready ? "Ready" : "Busy");
    display_draw_row(DISPLAY_ROW_2, "Cmd RX: %lu", (unsigned long)status->cmd_count);
}

/** @brief 执行器节点静态页面表（增删页面仅需增删本表条目，页码 [x/N] 自动更新） */
static const display_page_desc_t k_actuator_pages[] = {
    {"Actuator",  12, actuator_status_dirty, actuator_commit_status, actuator_render_state},
    {"Actu LoRa", 10, actuator_status_dirty, actuator_commit_status, actuator_render_link}
};

void display_actuator_update(const actuator_display_status_t *status, uint8_t key_value)
{
    display_nav_t nav = (key_value == KEY1_PRES) ? DISPLAY_NAV_NEXT : DISPLAY_NAV_NONE;

    if (s_pager_inited == 0U)
    {
        display_pager_init(&s_actuator_pager, k_actuator_pages,
                           (uint8_t)(sizeof(k_actuator_pages) / sizeof(k_actuator_pages[0])),
                           (uint8_t)ACTUATOR_PAGE_STATE);
        s_pager_inited = 1U;
    }

    (void)display_pager_run(&s_actuator_pager, status, nav);
}
