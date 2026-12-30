/**
 * @file    edge_automation.c
 * @brief   网关端断网边缘本地联动引擎与外部 Flash 规则持久化实现
 */
#include "edge_automation.h"
#include <stddef.h>
#include <string.h>

/* ==================== Flash 持久化格式定义 ==================== */

#define EDGE_FLASH_MAGIC   0x45444745UL /**< 'EDGE' 魔数 */
#define EDGE_FLASH_VERSION 1U           /**< 规则存储结构版本号 */
#define EDGE_DEVICE_SLOTS  6U           /**< 索引 0 保留，1~5 对应 control_device_t */
#define EDGE_MAX_COOLDOWN  3600U        /**< 单条规则冷却时间上限（秒） */

/**
 * @brief  写入 NOR Flash 规则扇区的持久化记录布局（带 CRC-32 校验）
 */
typedef struct
{
    uint32_t magic;                     /**< 魔数 EDGE_FLASH_MAGIC */
    uint16_t version;                   /**< 格式版本号 */
    uint8_t cloud_mode;                 /**< 0=manual, 1=auto */
    uint8_t rule_count;                 /**< 有效规则条数 */
    edge_rule_t rules[EDGE_MAX_RULES];  /**< 规则数组 */
    uint32_t crc32;                     /**< 除本字段外前部字节的 IEEE CRC-32 */
} edge_flash_record_t;

/* ==================== 模块静态状态 ==================== */

static offline_flash_ops_t s_flash_ops = {NULL, NULL, NULL};
static uint8_t s_flash_enabled = 0U;
static uint32_t s_flash_addr = 0UL;

static edge_ruleset_t s_ruleset = {0};
static uint32_t s_ruleset_revision = 0UL; /**< 规则集内容或模式变更版本号（用于 OLED 脏检测） */

/* 每条规则上次成功触发动作的毫秒时刻 */
static uint8_t s_rule_triggered[EDGE_MAX_RULES] = {0};
static uint32_t s_rule_last_ms[EDGE_MAX_RULES] = {0};

/* 各执行器通道最新已知状态与现场手动接管退避窗口 */
static uint8_t s_dev_known[EDGE_DEVICE_SLOTS] = {0};
static uint8_t s_dev_state[EDGE_DEVICE_SLOTS] = {0};
static uint8_t s_dev_manual_hold[EDGE_DEVICE_SLOTS] = {0};
static uint32_t s_dev_manual_start_ms[EDGE_DEVICE_SLOTS] = {0};

/* ==================== 内部工具：CRC-32 与规则校验 ==================== */

/**
 * @brief  计算字节序列的 IEEE 802.3 CRC-32 校验值
 * @param[in] data 输入字节缓冲指针
 * @param[in] len  字节长度
 * @return 32 位 CRC 校验值
 */
static uint32_t edge_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    size_t i;
    uint8_t bit;

    for (i = 0U; i < len; i++)
    {
        crc ^= (uint32_t)data[i];
        for (bit = 0U; bit < 8U; bit++)
        {
            if ((crc & 1UL) != 0UL)
            {
                crc = (crc >> 1) ^ 0xEDB88320UL;
            }
            else
            {
                crc >>= 1;
            }
        }
    }

    return ~crc;
}

/**
 * @brief  校验单条边缘规则的枚举范围与回差方向合法性
 * @param[in] r 待校验规则指针
 * @retval 1 合法
 * @retval 0 非法
 */
static uint8_t edge_validate_rule(const edge_rule_t *r)
{
    if (r == NULL)
    {
        return 0U;
    }
    if (r->metric > (uint8_t)EDGE_METRIC_CO2)
    {
        return 0U;
    }
    if (r->device < (uint8_t)CONTROL_DEVICE_FAN || r->device > (uint8_t)CONTROL_DEVICE_RELAY)
    {
        return 0U;
    }
    if (r->direction > (uint8_t)EDGE_DIR_ABOVE)
    {
        return 0U;
    }
    if (r->cooldown_sec > EDGE_MAX_COOLDOWN)
    {
        return 0U;
    }
    if (r->direction == (uint8_t)EDGE_DIR_BELOW && !(r->trigger_x10 < r->release_x10))
    {
        return 0U;
    }
    if (r->direction == (uint8_t)EDGE_DIR_ABOVE && !(r->trigger_x10 > r->release_x10))
    {
        return 0U;
    }
    return 1U;
}

/**
 * @brief  校验整套规则集的模式、条数及每条规则合法性
 * @param[in] set 待校验规则集指针
 * @retval 1 合法
 * @retval 0 非法
 */
static uint8_t edge_validate_ruleset(const edge_ruleset_t *set)
{
    uint8_t i;

    if (set == NULL || set->cloud_mode > 1U || set->rule_count > EDGE_MAX_RULES)
    {
        return 0U;
    }
    for (i = 0U; i < set->rule_count; i++)
    {
        if (!edge_validate_rule(&set->rules[i]))
        {
            return 0U;
        }
    }
    return 1U;
}

/**
 * @brief  跳过 JSON 空白字符
 * @param[in,out] cursor 当前扫描位置指针的引用
 * @param[in]     end    输入末尾边界指针
 */
static void skip_ws(const char **cursor, const char *end)
{
    while (*cursor < end && (**cursor == ' ' || **cursor == '\t' ||
                             **cursor == '\r' || **cursor == '\n'))
    {
        (*cursor)++;
    }
}

/**
 * @brief  匹配并消费指定字面量字符串
 * @param[in,out] cursor 当前扫描位置指针的引用
 * @param[in]     end    输入末尾边界指针
 * @param[in]     lit    待匹配字面量
 * @retval 1 匹配成功
 * @retval 0 未匹配
 */
static uint8_t consume_lit(const char **cursor, const char *end, const char *lit)
{
    size_t len = strlen(lit);
    if ((size_t)(end - *cursor) < len || memcmp(*cursor, lit, len) != 0)
    {
        return 0U;
    }
    *cursor += len;
    return 1U;
}

/**
 * @brief  解析有符号 32 位十进制整数（防溢出）
 * @param[in,out] cursor  当前扫描位置指针的引用
 * @param[in]     end     输入末尾边界指针
 * @param[out]    out_val 解析得到的有符号整数输出指针
 * @retval 1 解析成功
 * @retval 0 非法数字或溢出
 */
static uint8_t parse_int32(const char **cursor, const char *end, int32_t *out_val)
{
    const char *p;
    int8_t neg = 0;
    int64_t acc = 0;
    uint8_t digits = 0U;

    skip_ws(cursor, end);
    p = *cursor;
    if (p < end && *p == '-')
    {
        neg = 1;
        p++;
    }
    while (p < end && *p >= '0' && *p <= '9')
    {
        acc = acc * 10 + (int64_t)(*p - '0');
        if (acc > 2000000000LL)
        {
            return 0U;
        }
        p++;
        digits++;
    }
    if (digits == 0U)
    {
        return 0U;
    }
    *out_val = (int32_t)(neg ? -acc : acc);
    *cursor = p;
    return 1U;
}

/**
 * @brief  从传感器数据包按指标提取 0.1 精度定点整数值（同时检查对应传感器健康位）
 * @param[in]  data        传感器数据包指针
 * @param[in]  metric      目标监测指标枚举值
 * @param[out] out_val_x10 提取到的定点值输出指针
 * @retval 1 通道健康且提取成功
 * @retval 0 通道异常或指标非法
 */
static uint8_t edge_read_metric_x10(const sensor_data_t *data, uint8_t metric, int32_t *out_val_x10)
{
    float raw = 0.0f;
    uint8_t need_bit = 0U;

    switch ((edge_metric_t)metric)
    {
    case EDGE_METRIC_TEMP:
        need_bit = SENSOR_HEALTH_SHT30;
        raw = data->air_temp;
        break;
    case EDGE_METRIC_AIR_HUMI:
        need_bit = SENSOR_HEALTH_SHT30;
        raw = data->air_humi;
        break;
    case EDGE_METRIC_SOIL_HUMI:
        need_bit = SENSOR_HEALTH_SH393;
        raw = data->soil_humi;
        break;
    case EDGE_METRIC_LIGHT:
        need_bit = SENSOR_HEALTH_BH1750;
        raw = data->light;
        break;
    case EDGE_METRIC_PH:
        need_bit = SENSOR_HEALTH_PH4052;
        raw = data->ph;
        break;
    case EDGE_METRIC_CO2:
        need_bit = SENSOR_HEALTH_JW01;
        *out_val_x10 = (int32_t)data->co2 * 10;
        return ((data->health_mask & need_bit) != 0U) ? 1U : 0U;
    default:
        return 0U;
    }

    if ((data->health_mask & need_bit) == 0U)
    {
        return 0U;
    }

    /* 四舍五入转换为 0.1 定点整数 */
    if (raw >= 0.0f)
    {
        *out_val_x10 = (int32_t)(raw * 10.0f + 0.5f);
    }
    else
    {
        *out_val_x10 = (int32_t)(raw * 10.0f - 0.5f);
    }
    return 1U;
}

/**
 * @brief  尝试从 NOR Flash 加载已持久化的规则集（校验魔数、版本、CRC 与语义合法性）
 */
static void edge_load_from_flash(void)
{
    edge_flash_record_t rec;
    edge_ruleset_t loaded;
    uint32_t expected_crc;

    if (!s_flash_enabled)
    {
        return;
    }

    memset(&rec, 0, sizeof(rec));
    if (s_flash_ops.read(s_flash_addr, (uint8_t *)&rec, (uint32_t)sizeof(rec)) != 0U)
    {
        return;
    }

    if (rec.magic != EDGE_FLASH_MAGIC || rec.version != EDGE_FLASH_VERSION)
    {
        return;
    }

    expected_crc = edge_crc32((const uint8_t *)&rec, offsetof(edge_flash_record_t, crc32));
    if (expected_crc != rec.crc32)
    {
        return;
    }

    memset(&loaded, 0, sizeof(loaded));
    loaded.cloud_mode = rec.cloud_mode;
    loaded.rule_count = rec.rule_count;
    if (loaded.rule_count <= EDGE_MAX_RULES)
    {
        memcpy(loaded.rules, rec.rules, sizeof(loaded.rules));
    }

    if (edge_validate_ruleset(&loaded))
    {
        s_ruleset = loaded;
        s_ruleset_revision++;
    }
}

/* ==================== 对外接口实现 ==================== */

uint8_t edge_automation_init(const offline_flash_ops_t *ops, uint32_t flash_addr)
{
    memset(&s_ruleset, 0, sizeof(s_ruleset));
    s_ruleset_revision = 0UL;
    memset(s_rule_triggered, 0, sizeof(s_rule_triggered));
    memset(s_rule_last_ms, 0, sizeof(s_rule_last_ms));
    memset(s_dev_known, 0, sizeof(s_dev_known));
    memset(s_dev_state, 0, sizeof(s_dev_state));
    memset(s_dev_manual_hold, 0, sizeof(s_dev_manual_hold));
    memset(s_dev_manual_start_ms, 0, sizeof(s_dev_manual_start_ms));

    s_flash_enabled = 0U;
    s_flash_addr = 0UL;

    if (ops != NULL)
    {
        if (ops->read == NULL || ops->write == NULL || ops->erase_sector == NULL ||
            (flash_addr % OFFLINE_QUEUE_SECTOR_SIZE) != 0UL)
        {
            return EDGE_EINVAL;
        }
        s_flash_ops = *ops;
        s_flash_addr = flash_addr;
        s_flash_enabled = 1U;
        edge_load_from_flash();
    }

    return EDGE_EOK;
}

uint8_t edge_automation_parse_json(const char *json, size_t len, edge_ruleset_t *out_set)
{
    const char *cur;
    const char *end;
    edge_ruleset_t parsed;
    uint8_t seen = 0U;

    if (json == NULL || out_set == NULL || len == 0U || len > EDGE_RULES_JSON_MAX_LEN)
    {
        return 0U;
    }

    memset(&parsed, 0, sizeof(parsed));
    cur = json;
    end = json + len;

    skip_ws(&cur, end);
    if (!consume_lit(&cur, end, "{"))
    {
        return 0U;
    }

    for (;;)
    {
        uint8_t field = 0U;
        skip_ws(&cur, end);
        if (consume_lit(&cur, end, "\"m\""))
        {
            field = 1U;
        }
        else if (consume_lit(&cur, end, "\"r\""))
        {
            field = 2U;
        }
        else
        {
            return 0U;
        }

        if ((seen & field) != 0U)
        {
            return 0U;
        }
        seen |= field;

        skip_ws(&cur, end);
        if (!consume_lit(&cur, end, ":"))
        {
            return 0U;
        }
        skip_ws(&cur, end);

        if (field == 1U)
        {
            int32_t mode_val = 0;
            if (!parse_int32(&cur, end, &mode_val) || (mode_val != 0 && mode_val != 1))
            {
                return 0U;
            }
            parsed.cloud_mode = (uint8_t)mode_val;
        }
        else
        {
            if (!consume_lit(&cur, end, "["))
            {
                return 0U;
            }
            skip_ws(&cur, end);
            if (!consume_lit(&cur, end, "]"))
            {
                for (;;)
                {
                    int32_t vals[6];
                    uint8_t k;
                    edge_rule_t rule;

                    if (parsed.rule_count >= EDGE_MAX_RULES)
                    {
                        return 0U;
                    }
                    skip_ws(&cur, end);
                    if (!consume_lit(&cur, end, "["))
                    {
                        return 0U;
                    }
                    for (k = 0U; k < 6U; k++)
                    {
                        if (!parse_int32(&cur, end, &vals[k]))
                        {
                            return 0U;
                        }
                        skip_ws(&cur, end);
                        if (k < 5U)
                        {
                            if (!consume_lit(&cur, end, ","))
                            {
                                return 0U;
                            }
                        }
                        else
                        {
                            if (!consume_lit(&cur, end, "]"))
                            {
                                return 0U;
                            }
                        }
                    }

                    if (vals[0] < 0 || vals[0] > (int32_t)EDGE_METRIC_CO2 ||
                        vals[1] < (int32_t)CONTROL_DEVICE_FAN || vals[1] > (int32_t)CONTROL_DEVICE_RELAY ||
                        vals[2] < 0 || vals[2] > 1 ||
                        vals[5] < 0 || vals[5] > (int32_t)EDGE_MAX_COOLDOWN)
                    {
                        return 0U;
                    }

                    memset(&rule, 0, sizeof(rule));
                    rule.metric = (uint8_t)vals[0];
                    rule.device = (uint8_t)vals[1];
                    rule.direction = (uint8_t)vals[2];
                    rule.trigger_x10 = vals[3];
                    rule.release_x10 = vals[4];
                    rule.cooldown_sec = (uint16_t)vals[5];

                    if (!edge_validate_rule(&rule))
                    {
                        return 0U;
                    }

                    parsed.rules[parsed.rule_count++] = rule;

                    skip_ws(&cur, end);
                    if (consume_lit(&cur, end, "]"))
                    {
                        break;
                    }
                    if (!consume_lit(&cur, end, ","))
                    {
                        return 0U;
                    }
                }
            }
        }

        skip_ws(&cur, end);
        if (consume_lit(&cur, end, "}"))
        {
            break;
        }
        if (!consume_lit(&cur, end, ","))
        {
            return 0U;
        }
    }

    skip_ws(&cur, end);
    if (seen != 3U || cur != end || !edge_validate_ruleset(&parsed))
    {
        return 0U;
    }

    *out_set = parsed;
    return 1U;
}

uint8_t edge_automation_apply_and_save(const edge_ruleset_t *set)
{
    edge_ruleset_t clean_set;
    edge_flash_record_t rec;

    if (!edge_validate_ruleset(set))
    {
        return EDGE_EINVAL;
    }

    /* 标准化未使用槽位，确保 memcmp 准确避免无意义的 Flash 擦写 */
    memset(&clean_set, 0, sizeof(clean_set));
    clean_set.cloud_mode = set->cloud_mode;
    clean_set.rule_count = set->rule_count;
    if (clean_set.rule_count > 0U)
    {
        memcpy(clean_set.rules, set->rules, (size_t)clean_set.rule_count * sizeof(edge_rule_t));
    }

    if (memcmp(&s_ruleset, &clean_set, sizeof(s_ruleset)) == 0)
    {
        return EDGE_EOK;
    }

    s_ruleset = clean_set;
    s_ruleset_revision++;
    memset(s_rule_triggered, 0, sizeof(s_rule_triggered));
    memset(s_rule_last_ms, 0, sizeof(s_rule_last_ms));

    if (!s_flash_enabled)
    {
        return EDGE_EOK;
    }

    memset(&rec, 0, sizeof(rec));
    rec.magic = EDGE_FLASH_MAGIC;
    rec.version = EDGE_FLASH_VERSION;
    rec.cloud_mode = clean_set.cloud_mode;
    rec.rule_count = clean_set.rule_count;
    memcpy(rec.rules, clean_set.rules, sizeof(rec.rules));
    rec.crc32 = edge_crc32((const uint8_t *)&rec, offsetof(edge_flash_record_t, crc32));

    if (s_flash_ops.erase_sector(s_flash_addr) != 0U)
    {
        return EDGE_EIO;
    }
    if (s_flash_ops.write(s_flash_addr, (const uint8_t *)&rec, (uint32_t)sizeof(rec)) != 0U)
    {
        return EDGE_EIO;
    }

    return EDGE_EOK;
}

void edge_automation_notify_device_state(control_device_t device,
                                         control_state_t state,
                                         uint8_t is_manual_override,
                                         uint32_t now_ms)
{
    uint8_t idx = (uint8_t)device;

    if (idx < (uint8_t)CONTROL_DEVICE_FAN || idx > (uint8_t)CONTROL_DEVICE_RELAY)
    {
        return;
    }

    s_dev_known[idx] = 1U;
    s_dev_state[idx] = (state == CONTROL_STATE_ON) ? 1U : 0U;

    if (is_manual_override != 0U)
    {
        s_dev_manual_hold[idx] = 1U;
        s_dev_manual_start_ms[idx] = now_ms;
    }
}

uint8_t edge_automation_evaluate(const sensor_data_t *data,
                                 uint8_t nb_online,
                                 uint32_t now_ms,
                                 control_cmd_t *out_cmds,
                                 uint8_t max_cmds)
{
    uint8_t i;
    uint8_t emitted = 0U;
    uint8_t dev_pending_on[EDGE_DEVICE_SLOTS] = {0};
    uint8_t dev_pending_off[EDGE_DEVICE_SLOTS] = {0};
    int8_t dev_on_rule[EDGE_DEVICE_SLOTS];
    int8_t dev_off_rule[EDGE_DEVICE_SLOTS];
    uint8_t dev_idx;

    if (data == NULL || !data->data_valid || out_cmds == NULL || max_cmds == 0U)
    {
        return 0U;
    }

    /* 联网时由云端主导，手动模式或无规则时不执行边缘动作 */
    if (!edge_automation_is_active(nb_online))
    {
        return 0U;
    }

    memset(dev_on_rule, -1, sizeof(dev_on_rule));
    memset(dev_off_rule, -1, sizeof(dev_off_rule));

    for (i = 0U; i < s_ruleset.rule_count; i++)
    {
        const edge_rule_t *r = &s_ruleset.rules[i];
        int32_t val_x10 = 0;
        int8_t desired = -1;

        if (!edge_read_metric_x10(data, r->metric, &val_x10))
        {
            continue;
        }

        if (r->direction == (uint8_t)EDGE_DIR_ABOVE)
        {
            if (val_x10 > r->trigger_x10)
            {
                desired = 1;
            }
            else if (val_x10 < r->release_x10)
            {
                desired = 0;
            }
        }
        else
        {
            if (val_x10 < r->trigger_x10)
            {
                desired = 1;
            }
            else if (val_x10 > r->release_x10)
            {
                desired = 0;
            }
        }

        if (desired < 0)
        {
            continue;
        }

        /* 冷却期内跳过同一规则重复触发 */
        if (s_rule_triggered[i] != 0U && r->cooldown_sec > 0U)
        {
            uint32_t cool_ms = (uint32_t)r->cooldown_sec * 1000UL;
            if ((uint32_t)(now_ms - s_rule_last_ms[i]) < cool_ms)
            {
                continue;
            }
        }

        dev_idx = r->device;
        if (desired == 1)
        {
            dev_pending_on[dev_idx] = 1U;
            if (dev_on_rule[dev_idx] < 0)
            {
                dev_on_rule[dev_idx] = (int8_t)i;
            }
        }
        else
        {
            dev_pending_off[dev_idx] = 1U;
            if (dev_off_rule[dev_idx] < 0)
            {
                dev_off_rule[dev_idx] = (int8_t)i;
            }
        }
    }

    /* 按设备聚合（与云端引擎一致：同一设备多条规则冲突时“开启优先于关闭”） */
    for (dev_idx = (uint8_t)CONTROL_DEVICE_FAN; dev_idx <= (uint8_t)CONTROL_DEVICE_RELAY; dev_idx++)
    {
        uint8_t target_state;
        int8_t rule_idx;

        if (emitted >= max_cmds)
        {
            break;
        }

        /* 若该设备正处于执行端现场手动接管退避窗口内，尊重人工操作 */
        if (s_dev_manual_hold[dev_idx] != 0U)
        {
            if ((uint32_t)(now_ms - s_dev_manual_start_ms[dev_idx]) < EDGE_MANUAL_HOLD_MS)
            {
                continue;
            }
            s_dev_manual_hold[dev_idx] = 0U;
        }

        if (dev_pending_on[dev_idx] != 0U)
        {
            target_state = 1U;
            rule_idx = dev_on_rule[dev_idx];
        }
        else if (dev_pending_off[dev_idx] != 0U)
        {
            target_state = 0U;
            rule_idx = dev_off_rule[dev_idx];
        }
        else
        {
            continue;
        }

        /* 设备已处于目标状态时无需重复发 LoRa 帧 */
        if (s_dev_known[dev_idx] != 0U && s_dev_state[dev_idx] == target_state)
        {
            continue;
        }

        out_cmds[emitted].device = (control_device_t)dev_idx;
        out_cmds[emitted].state = (target_state != 0U) ? CONTROL_STATE_ON : CONTROL_STATE_OFF;
        emitted++;

        /* 乐观更新已知状态并记录触发时间戳，避免下 3 秒重复下发 */
        s_dev_known[dev_idx] = 1U;
        s_dev_state[dev_idx] = target_state;
        if (rule_idx >= 0 && (uint8_t)rule_idx < EDGE_MAX_RULES)
        {
            s_rule_triggered[(uint8_t)rule_idx] = 1U;
            s_rule_last_ms[(uint8_t)rule_idx] = now_ms;
        }
    }

    return emitted;
}

uint8_t edge_automation_is_active(uint8_t nb_online)
{
    return (nb_online == 0U && s_ruleset.cloud_mode == 1U && s_ruleset.rule_count > 0U) ? 1U : 0U;
}

void edge_automation_invalidate_device_state(control_device_t device)
{
    uint8_t idx = (uint8_t)device;
    if (idx >= (uint8_t)CONTROL_DEVICE_FAN && idx <= (uint8_t)CONTROL_DEVICE_RELAY)
    {
        s_dev_known[idx] = 0U;
    }
}

uint8_t edge_automation_get_rule_count(void)
{
    return s_ruleset.rule_count;
}

uint8_t edge_automation_get_mode(void)
{
    return s_ruleset.cloud_mode;
}

void edge_automation_get_ruleset(edge_ruleset_t *out_set)
{
    if (out_set == NULL)
    {
        return;
    }
    *out_set = s_ruleset;
}

uint32_t edge_automation_get_revision(void)
{
    return s_ruleset_revision;
}
