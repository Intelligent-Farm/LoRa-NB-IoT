/**
 * @file    display_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）专属 OLED 表驱动多页显示实现
 */
#include "display_gateway.h"
#include <stddef.h>
#include <string.h>
#include "key.h"

/**
 * @brief  网关端页面渲染上下文
 */
typedef struct
{
    const sensor_data_t *data;
    const comm_status_t *comm;
} gateway_display_ctx_t;

static sensor_data_t s_last_data = {0};
static comm_status_t s_last_comm = {0};
static display_pager_t s_gateway_pager;
static uint8_t s_pager_inited = 0U;

/**
 * @brief  判断网关环境页是否需要刷新
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 * @retval 1 数据变化超过阈值
 * @retval 0 无需刷新
 */
static uint8_t gateway_env_dirty(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    return (c != NULL) ? display_env_data_changed(c->data, &s_last_data) : 0U;
}

/**
 * @brief  判断网关土壤页是否需要刷新
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 * @retval 1 数据变化超过阈值
 * @retval 0 无需刷新
 */
static uint8_t gateway_soil_dirty(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    return (c != NULL) ? display_soil_data_changed(c->data, &s_last_data) : 0U;
}

/**
 * @brief  判断网关综合状态页是否需要刷新
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 * @retval 1 通信、存储或边缘联动状态变化
 * @retval 0 无需刷新
 */
static uint8_t gateway_comm_dirty(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    if (c == NULL || c->comm == NULL)
    {
        return 0U;
    }
    return (memcmp(c->comm, &s_last_comm, sizeof(s_last_comm)) != 0) ? 1U : 0U;
}

/**
 * @brief  提交网关传感数据快照
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_commit_sensor(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    if (c != NULL && c->data != NULL)
    {
        s_last_data = *c->data;
    }
}

/**
 * @brief  提交网关通信与存储状态快照
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_commit_comm(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    if (c != NULL && c->comm != NULL)
    {
        s_last_comm = *c->comm;
    }
}

/**
 * @brief  渲染网关环境页正文
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_render_env(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    display_render_env_body((c != NULL) ? c->data : NULL);
}

/**
 * @brief  渲染网关土壤与气体页正文
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_render_soil(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    display_render_soil_body((c != NULL) ? c->data : NULL);
}

/**
 * @brief  渲染网关 LoRa、NB-IoT、边缘联动与 Flash 缓存综合页正文
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_render_comm(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    const comm_status_t *comm = (c != NULL) ? c->comm : NULL;

    if (comm == NULL)
    {
        display_draw_row(DISPLAY_ROW_0, "LoRa: ?");
        display_draw_row(DISPLAY_ROW_1, "NB-IoT: ?");
        return;
    }

    if (comm->edge_active)
    {
        display_draw_row(DISPLAY_ROW_0, "LoRa:%s EDGE:ON", comm->lora_ready ? "OK" : "BS");
    }
    else if (comm->edge_rule_count > 0U)
    {
        display_draw_row(DISPLAY_ROW_0, "LoRa:%s Rule:%u",
                         comm->lora_ready ? "OK" : "BS",
                         (unsigned int)comm->edge_rule_count);
    }
    else
    {
        display_draw_row(DISPLAY_ROW_0, "LoRa: %s", comm->lora_ready ? "Ready" : "Busy");
    }

    if (comm->nbiot_connected)
    {
        display_draw_row(DISPLAY_ROW_1, "NB: OK   CSQ:%d", (int)comm->nbiot_rssi);
    }
    else
    {
        display_draw_row(DISPLAY_ROW_1, "NB: Off  CSQ:%d", (int)comm->nbiot_rssi);
    }

    if (comm->flash_ready)
    {
        display_draw_row(DISPLAY_ROW_2, "FL:OK Buf:%u", (unsigned int)comm->cached_count);
    }
    else
    {
        display_draw_row(DISPLAY_ROW_2, "FL:Err %06lX", (unsigned long)comm->flash_jedec_id);
    }
}

/** @brief 网关端静态页面表（增删页面仅需增删本表条目，页码 [x/N] 自动更新） */
static const display_page_desc_t k_gateway_pages[] = {
    {"Ambient",    16, gateway_env_dirty,  gateway_commit_sensor, gateway_render_env},
    {"Subsurface",  6, gateway_soil_dirty, gateway_commit_sensor, gateway_render_soil},
    {"Gateway",    16, gateway_comm_dirty, gateway_commit_comm,   gateway_render_comm}
};

void display_gateway_update(const sensor_data_t *data, const comm_status_t *comm,
                            uint8_t key_value)
{
    gateway_display_ctx_t ctx;
    display_nav_t nav = (key_value == KEY1_PRES) ? DISPLAY_NAV_NEXT : DISPLAY_NAV_NONE;

    if (s_pager_inited == 0U)
    {
        display_pager_init(&s_gateway_pager, k_gateway_pages,
                           (uint8_t)(sizeof(k_gateway_pages) / sizeof(k_gateway_pages[0])),
                           (uint8_t)GATEWAY_PAGE_COMM);
        s_pager_inited = 1U;
    }

    ctx.data = data;
    ctx.comm = comm;
    (void)display_pager_run(&s_gateway_pager, &ctx, nav);
}
