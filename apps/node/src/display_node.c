/**
 * @file    display_node.c
 * @brief   采集节点（DEVICE_NODE）专属 OLED 表驱动多页显示实现
 */
#include "display_node.h"
#include <stddef.h>
#include <string.h>
#include "key.h"

/**
 * @brief  采集节点页面渲染上下文
 */
typedef struct
{
    const sensor_data_t *data;
    const node_display_status_t *status;
} node_display_ctx_t;

static sensor_data_t s_last_data = {0};
static node_display_status_t s_last_status = {0};
static display_pager_t s_node_pager;
static uint8_t s_pager_inited = 0U;

/**
 * @brief  判断采集节点环境页是否需要刷新
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 * @retval 1 数据变化超过阈值
 * @retval 0 无需刷新
 */
static uint8_t node_env_dirty(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    return (c != NULL) ? display_env_data_changed(c->data, &s_last_data) : 0U;
}

/**
 * @brief  判断采集节点土壤页是否需要刷新
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 * @retval 1 数据变化超过阈值
 * @retval 0 无需刷新
 */
static uint8_t node_soil_dirty(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    return (c != NULL) ? display_soil_data_changed(c->data, &s_last_data) : 0U;
}

/**
 * @brief  判断采集节点链路页是否需要刷新
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 * @retval 1 状态变化
 * @retval 0 无需刷新
 */
static uint8_t node_link_dirty(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    if (c == NULL || c->status == NULL)
    {
        return 0U;
    }
    return (memcmp(c->status, &s_last_status, sizeof(s_last_status)) != 0) ? 1U : 0U;
}

/**
 * @brief  提交采集节点传感数据快照
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 */
static void node_commit_sensor(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    if (c != NULL && c->data != NULL)
    {
        s_last_data = *c->data;
    }
}

/**
 * @brief  提交采集节点链路状态快照
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 */
static void node_commit_status(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    if (c != NULL && c->status != NULL)
    {
        s_last_status = *c->status;
    }
}

/**
 * @brief  渲染采集节点环境页正文
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 */
static void node_render_env(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    display_render_env_body((c != NULL) ? c->data : NULL);
}

/**
 * @brief  渲染采集节点土壤与气体页正文
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 */
static void node_render_soil(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    display_render_soil_body((c != NULL) ? c->data : NULL);
}

/**
 * @brief  渲染采集节点 LoRa 链路与传感健康页正文
 * @param[in] ctx 指向 node_display_ctx_t 的上下文指针
 */
static void node_render_link(const void *ctx)
{
    const node_display_ctx_t *c = (const node_display_ctx_t *)ctx;
    const node_display_status_t *status = (c != NULL) ? c->status : NULL;

    if (status == NULL)
    {
        display_draw_row(DISPLAY_ROW_0, "LoRa: ?");
        display_draw_row(DISPLAY_ROW_1, "Sensor: ?");
        return;
    }

    display_draw_row(DISPLAY_ROW_0, "LoRa: %s", status->lora_ready ? "Ready" : "Busy");
    if (!status->sensor_valid || status->sensor_healthy_cnt == 0U)
    {
        display_draw_row(DISPLAY_ROW_1, "Sens: 0/5 Wait");
    }
    else if (status->sensor_healthy_cnt >= 5U)
    {
        display_draw_row(DISPLAY_ROW_1, "Sens: 5/5 OK");
    }
    else
    {
        display_draw_row(DISPLAY_ROW_1, "Sens: %u/5 !", (unsigned int)status->sensor_healthy_cnt);
    }
    display_draw_row(DISPLAY_ROW_2, "TX OK: %lu", (unsigned long)status->tx_count);
}

/** @brief 采集节点静态页面表（增删页面仅需增删本表条目，页码 [x/N] 自动更新） */
static const display_page_desc_t k_node_pages[] = {
    {"Ambient",    16, node_env_dirty,  node_commit_sensor, node_render_env},
    {"Subsurface",  6, node_soil_dirty, node_commit_sensor, node_render_soil},
    {"Node LoRa",  10, node_link_dirty, node_commit_status, node_render_link}
};

void display_node_update(const sensor_data_t *data, const node_display_status_t *status,
                         uint8_t key_value)
{
    node_display_ctx_t ctx;
    display_nav_t nav = (key_value == KEY1_PRES) ? DISPLAY_NAV_NEXT : DISPLAY_NAV_NONE;

    if (s_pager_inited == 0U)
    {
        display_pager_init(&s_node_pager, k_node_pages,
                           (uint8_t)(sizeof(k_node_pages) / sizeof(k_node_pages[0])),
                           (uint8_t)NODE_PAGE_ENV);
        s_pager_inited = 1U;
    }

    ctx.data = data;
    ctx.status = status;
    (void)display_pager_run(&s_node_pager, &ctx, nav);
}
