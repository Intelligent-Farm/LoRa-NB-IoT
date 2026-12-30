/**
 * @file    display_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）专属 OLED 表驱动多页显示实现
 */
#include "display_gateway.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "edge_automation.h"
#include "key.h"

/**
 * @brief  网关端页面渲染上下文
 */
typedef struct
{
    const sensor_data_t *data;
    const comm_status_t *comm;
    uint32_t rules_rev;
    uint8_t rule_index;
} gateway_display_ctx_t;

static sensor_data_t s_last_data = {0};
static comm_status_t s_last_comm = {0};
static uint32_t s_last_rules_rev = 0xFFFFFFFFUL;
static uint8_t s_last_rule_index = 0xFFU;
static uint8_t s_last_rules_edge_active = 0xFFU;
static uint8_t s_rule_index = 0U;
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

/**
 * @brief  将监测指标枚举转换为 OLED 紧凑显示标签
 * @param[in] metric 边缘联动指标枚举值
 * @return 紧凑 ASCII 标签字符串
 */
static const char *gateway_metric_label(uint8_t metric)
{
    switch ((edge_metric_t)metric)
    {
    case EDGE_METRIC_TEMP:
        return "Temp";
    case EDGE_METRIC_AIR_HUMI:
        return "AirH";
    case EDGE_METRIC_SOIL_HUMI:
        return "Soil";
    case EDGE_METRIC_LIGHT:
        return "Lux";
    case EDGE_METRIC_PH:
        return "pH";
    case EDGE_METRIC_CO2:
        return "CO2";
    default:
        return "?";
    }
}

/**
 * @brief  将执行器枚举转换为 OLED 紧凑显示名称
 * @param[in] device 目标执行器枚举值
 * @return 紧凑 ASCII 设备名称
 */
static const char *gateway_device_label(uint8_t device)
{
    switch ((control_device_t)device)
    {
    case CONTROL_DEVICE_FAN:
        return "Fan";
    case CONTROL_DEVICE_PUMP:
        return "Pump";
    case CONTROL_DEVICE_LIGHT:
        return "Light";
    case CONTROL_DEVICE_VALVE:
        return "Valve";
    case CONTROL_DEVICE_RELAY:
        return "Relay";
    default:
        return "?";
    }
}

/**
 * @brief  将 0.1 精度定点整数格式化为紧凑十进制文本（整十省略 .0，负小数保留负号）
 * @param[in]  val_x10 定点阈值（实际值 × 10）
 * @param[out] buf     输出字符串缓冲
 * @param[in]  size    缓冲区字节容量
 */
static void gateway_format_x10(int32_t val_x10, char *buf, size_t size)
{
    uint8_t neg = (val_x10 < 0) ? 1U : 0U;
    uint32_t abs_v = neg ? ((uint32_t)(-(val_x10 + 1)) + 1UL) : (uint32_t)val_x10;
    unsigned long whole = (unsigned long)(abs_v / 10UL);
    unsigned long frac = (unsigned long)(abs_v % 10UL);

    if (frac == 0UL)
    {
        (void)snprintf(buf, size, "%s%lu", neg ? "-" : "", whole);
    }
    else
    {
        (void)snprintf(buf, size, "%s%lu.%lu", neg ? "-" : "", whole, frac);
    }
}

/**
 * @brief  判断网关边缘联动规则页是否需要刷新
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 * @retval 1 规则版本、当前查看索引或边缘激活状态发生变化
 * @retval 0 无需刷新
 */
static uint8_t gateway_rules_dirty(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    uint8_t edge_active;

    if (c == NULL)
    {
        return 0U;
    }

    edge_active = (c->comm != NULL && c->comm->edge_active != 0U) ? 1U : 0U;
    return (c->rules_rev != s_last_rules_rev ||
            c->rule_index != s_last_rule_index ||
            edge_active != s_last_rules_edge_active)
               ? 1U
               : 0U;
}

/**
 * @brief  提交网关边缘联动规则页快照
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_commit_rules(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    if (c != NULL)
    {
        s_last_rules_rev = c->rules_rev;
        s_last_rule_index = c->rule_index;
        s_last_rules_edge_active = (c->comm != NULL && c->comm->edge_active != 0U) ? 1U : 0U;
    }
}

/**
 * @brief  渲染网关边缘联动规则单条详情页正文（支持 KEY0 短按切条）
 * @param[in] ctx 指向 gateway_display_ctx_t 的上下文指针
 */
static void gateway_render_rules(const void *ctx)
{
    const gateway_display_ctx_t *c = (const gateway_display_ctx_t *)ctx;
    edge_ruleset_t set;
    uint8_t idx;
    const edge_rule_t *r;
    char trig_buf[12];
    char rel_buf[12];
    const char *edge_str;
    char on_op;
    char off_op;

    edge_automation_get_ruleset(&set);
    if (set.rule_count == 0U)
    {
        display_draw_row(DISPLAY_ROW_0, "Mode: %s", set.cloud_mode ? "AUTO" : "MANUAL");
        display_draw_row(DISPLAY_ROW_1, "No active rules");
        display_draw_row(DISPLAY_ROW_2, "Sync from cloud");
        return;
    }

    idx = (c != NULL && c->rule_index < set.rule_count) ? c->rule_index : 0U;
    r = &set.rules[idx];
    gateway_format_x10(r->trigger_x10, trig_buf, sizeof(trig_buf));
    gateway_format_x10(r->release_x10, rel_buf, sizeof(rel_buf));

    on_op = (r->direction == (uint8_t)EDGE_DIR_ABOVE) ? '>' : '<';
    off_op = (r->direction == (uint8_t)EDGE_DIR_ABOVE) ? '<' : '>';

    if (c != NULL && c->comm != NULL && c->comm->edge_active != 0U)
    {
        edge_str = "EDGE:ON";
    }
    else if (set.cloud_mode != 0U)
    {
        edge_str = "EDGE:STBY";
    }
    else
    {
        edge_str = "EDGE:OFF";
    }

    display_draw_row(DISPLAY_ROW_0, "#%u/%u %-4s %s",
                     (unsigned int)(idx + 1U),
                     (unsigned int)set.rule_count,
                     set.cloud_mode ? "AUTO" : "MAN",
                     gateway_device_label(r->device));
    display_draw_row(DISPLAY_ROW_1, "%s %c%s %c%s",
                     gateway_metric_label(r->metric),
                     on_op, trig_buf,
                     off_op, rel_buf);
    display_draw_row(DISPLAY_ROW_2, "CD:%us %s",
                     (unsigned int)r->cooldown_sec,
                     edge_str);
}

/** @brief 网关端静态页面表（增删页面仅需增删本表条目，页码 [x/N] 自动更新） */
static const display_page_desc_t k_gateway_pages[] = {
    {"Ambient",    16, gateway_env_dirty,   gateway_commit_sensor, gateway_render_env},
    {"Subsurface",  6, gateway_soil_dirty,  gateway_commit_sensor, gateway_render_soil},
    {"Gateway",    16, gateway_comm_dirty,  gateway_commit_comm,   gateway_render_comm},
    {"Rules",      24, gateway_rules_dirty, gateway_commit_rules,  gateway_render_rules}
};

void display_gateway_update(const sensor_data_t *data, const comm_status_t *comm,
                            uint8_t key_value)
{
    gateway_display_ctx_t ctx;
    display_nav_t nav = (key_value == KEY1_PRES) ? DISPLAY_NAV_NEXT : DISPLAY_NAV_NONE;
    uint8_t rule_count = edge_automation_get_rule_count();

    if (s_pager_inited == 0U)
    {
        display_pager_init(&s_gateway_pager, k_gateway_pages,
                           (uint8_t)(sizeof(k_gateway_pages) / sizeof(k_gateway_pages[0])),
                           (uint8_t)GATEWAY_PAGE_COMM);
        s_pager_inited = 1U;
    }

    if (rule_count == 0U || s_rule_index >= rule_count)
    {
        s_rule_index = 0U;
    }

    /* KEY0 短按：非规则页时快捷进入 Rules 页；已在 Rules 页时循环切换下一条规则 */
    if (key_value == KEY0_PRES)
    {
        (void)display_error_is_holding(1U);
        if (display_pager_current(&s_gateway_pager) != (uint8_t)GATEWAY_PAGE_RULES)
        {
            display_pager_jump(&s_gateway_pager, (uint8_t)GATEWAY_PAGE_RULES);
        }
        else if (rule_count > 1U)
        {
            s_rule_index = (uint8_t)((s_rule_index + 1U) % rule_count);
        }
    }

    ctx.data = data;
    ctx.comm = comm;
    ctx.rules_rev = edge_automation_get_revision();
    ctx.rule_index = s_rule_index;
    (void)display_pager_run(&s_gateway_pager, &ctx, nav);
}
