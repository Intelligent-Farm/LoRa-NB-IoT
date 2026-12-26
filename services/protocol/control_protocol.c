/**
 * @file    control_protocol.c
 * @brief   云端下行控制指令与执行回执（ACK）JSON 严格编解码实现
 */
#include "control_protocol.h"
#include <stdio.h>
#include <string.h>

static const struct
{
    control_device_t device;
    const char *json_name;
} k_device_names[] = {
    {CONTROL_DEVICE_FAN, "\"fan\""},
    {CONTROL_DEVICE_PUMP, "\"pump\""},
    {CONTROL_DEVICE_LIGHT, "\"light\""},
    {CONTROL_DEVICE_VALVE, "\"valve\""},
    {CONTROL_DEVICE_RELAY, "\"relay\""}};

/**
 * @brief  跳过当前位置连续的 JSON 空白字符（空格、`\t`、`\r`、`\n`）
 * @param[in,out] cursor 当前解析位置指针的引用
 * @param[in]     end    输入缓冲区结束边界指针
 */
static void skip_whitespace(const char **cursor, const char *end)
{
    while (*cursor < end && (**cursor == ' ' || **cursor == '\t' ||
                             **cursor == '\r' || **cursor == '\n'))
    {
        (*cursor)++;
    }
}

/**
 * @brief  尝试在游标处匹配并消费指定字面量文本（严格限界不越界）
 * @param[in,out] cursor 当前解析位置指针的引用（仅完整匹配时前移）
 * @param[in]     end    输入缓冲区结束边界指针
 * @param[in]     text   期望匹配的字面量字符串
 * @retval 1 匹配成功并已前移游标
 * @retval 0 未匹配（游标不变）
 */
static int consume(const char **cursor, const char *end, const char *text)
{
    size_t len = strlen(text);
    if ((size_t)(end - *cursor) < len || memcmp(*cursor, text, len) != 0)
    {
        return 0;
    }
    *cursor += len;
    return 1;
}

/**
 * @brief  解析并消费 JSON 中的设备名称字符串值
 * @param[in,out] cursor  当前解析位置指针的引用
 * @param[in]     end     输入缓冲区结束边界指针
 * @param[out]    out_dev 解析得到的设备类型枚举输出指针
 * @retval 1 匹配到受支持的设备名
 * @retval 0 未知设备名或格式错误
 */
static int parse_device_value(const char **cursor, const char *end, control_device_t *out_dev)
{
    size_t i;

    for (i = 0U; i < sizeof(k_device_names) / sizeof(k_device_names[0]); i++)
    {
        if (consume(cursor, end, k_device_names[i].json_name))
        {
            *out_dev = k_device_names[i].device;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  根据设备类型枚举查找对应的带双引号 JSON 设备名
 * @param[in] device 设备类型枚举
 * @return 对应的 JSON 设备名字面量指针；未知设备返回 NULL
 */
static const char *find_device_json_name(control_device_t device)
{
    size_t i;

    for (i = 0U; i < sizeof(k_device_names) / sizeof(k_device_names[0]); i++)
    {
        if (k_device_names[i].device == device)
        {
            return k_device_names[i].json_name;
        }
    }
    return NULL;
}

int control_protocol_parse(const char *json, size_t len, control_cmd_t *out_cmd)
{
    const char *cursor;
    const char *end;
    control_cmd_t command = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF};
    unsigned int seen = 0U;
    unsigned int field;

    if (json == NULL || out_cmd == NULL || len == 0U || len > CONTROL_JSON_MAX_LEN)
    {
        return 0;
    }
    cursor = json;
    end = json + len;
    skip_whitespace(&cursor, end);
    if (!consume(&cursor, end, "{"))
    {
        return 0;
    }

    for (;;)
    {
        skip_whitespace(&cursor, end);
        if (consume(&cursor, end, "\"device\""))
        {
            field = 1U;
        }
        else if (consume(&cursor, end, "\"state\""))
        {
            field = 2U;
        }
        else
        {
            return 0;
        }
        if ((seen & field) != 0U)
        {
            return 0;
        }
        seen |= field;
        skip_whitespace(&cursor, end);
        if (!consume(&cursor, end, ":"))
        {
            return 0;
        }
        skip_whitespace(&cursor, end);

        if (field == 1U)
        {
            if (!parse_device_value(&cursor, end, &command.device))
            {
                return 0;
            }
        }
        else
        {
            if (consume(&cursor, end, "0"))
            {
                command.state = CONTROL_STATE_OFF;
            }
            else if (consume(&cursor, end, "1"))
            {
                command.state = CONTROL_STATE_ON;
            }
            else
            {
                return 0;
            }
        }

        skip_whitespace(&cursor, end);
        if (consume(&cursor, end, "}"))
        {
            break;
        }
        if (!consume(&cursor, end, ","))
        {
            return 0;
        }
    }

    skip_whitespace(&cursor, end);
    if (seen != 3U || cursor != end)
    {
        return 0;
    }
    *out_cmd = command;
    return 1;
}

int control_protocol_pack(const control_cmd_t *cmd, char *buffer, size_t capacity)
{
    char json[CONTROL_JSON_MAX_LEN + 1U];
    const char *dev_name;
    int len;

    if (cmd == NULL || buffer == NULL || capacity == 0U ||
        (cmd->state != CONTROL_STATE_OFF && cmd->state != CONTROL_STATE_ON))
    {
        return -1;
    }

    dev_name = find_device_json_name(cmd->device);
    if (dev_name == NULL)
    {
        return -1;
    }

    len = snprintf(json, sizeof(json), "{\"device\":%s,\"state\":%u}",
                   dev_name, (unsigned int)cmd->state);
    if (len < 0 || (size_t)len >= sizeof(json) || (size_t)len >= capacity)
    {
        return -1;
    }
    memcpy(buffer, json, (size_t)len + 1U);
    return len;
}

int control_ack_parse(const char *json, size_t len, control_ack_t *out_ack)
{
    const char *cursor;
    const char *end;
    control_ack_t ack = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF, 0U};
    unsigned int seen = 0U;
    unsigned int field;

    if (json == NULL || out_ack == NULL || len == 0U || len > CONTROL_ACK_JSON_MAX_LEN)
    {
        return 0;
    }

    cursor = json;
    end = json + len;
    skip_whitespace(&cursor, end);
    if (!consume(&cursor, end, "{"))
    {
        return 0;
    }

    for (;;)
    {
        skip_whitespace(&cursor, end);
        if (consume(&cursor, end, "\"ack\""))
        {
            field = 1U;
        }
        else if (consume(&cursor, end, "\"device\""))
        {
            field = 2U;
        }
        else if (consume(&cursor, end, "\"state\""))
        {
            field = 4U;
        }
        else if (consume(&cursor, end, "\"ok\""))
        {
            field = 8U;
        }
        else
        {
            return 0;
        }

        if ((seen & field) != 0U)
        {
            return 0;
        }
        seen |= field;

        skip_whitespace(&cursor, end);
        if (!consume(&cursor, end, ":"))
        {
            return 0;
        }
        skip_whitespace(&cursor, end);

        if (field == 1U)
        {
            if (!consume(&cursor, end, "1"))
            {
                return 0;
            }
        }
        else if (field == 2U)
        {
            if (!parse_device_value(&cursor, end, &ack.device))
            {
                return 0;
            }
        }
        else if (field == 4U)
        {
            if (consume(&cursor, end, "0"))
            {
                ack.state = CONTROL_STATE_OFF;
            }
            else if (consume(&cursor, end, "1"))
            {
                ack.state = CONTROL_STATE_ON;
            }
            else
            {
                return 0;
            }
        }
        else
        {
            if (consume(&cursor, end, "0"))
            {
                ack.ok = 0U;
            }
            else if (consume(&cursor, end, "1"))
            {
                ack.ok = 1U;
            }
            else
            {
                return 0;
            }
        }

        skip_whitespace(&cursor, end);
        if (consume(&cursor, end, "}"))
        {
            break;
        }
        if (!consume(&cursor, end, ","))
        {
            return 0;
        }
    }

    skip_whitespace(&cursor, end);
    if (seen != 15U || cursor != end)
    {
        return 0;
    }

    *out_ack = ack;
    return 1;
}

int control_ack_pack(const control_ack_t *ack, char *buffer, size_t capacity)
{
    char json[CONTROL_ACK_JSON_MAX_LEN + 1U];
    const char *dev_name;
    int len;

    if (ack == NULL || buffer == NULL || capacity == 0U ||
        (ack->state != CONTROL_STATE_OFF && ack->state != CONTROL_STATE_ON) ||
        (ack->ok != 0U && ack->ok != 1U))
    {
        return -1;
    }

    dev_name = find_device_json_name(ack->device);
    if (dev_name == NULL)
    {
        return -1;
    }

    len = snprintf(json, sizeof(json), "{\"ack\":1,\"device\":%s,\"state\":%u,\"ok\":%u}",
                   dev_name, (unsigned int)ack->state, (unsigned int)ack->ok);
    if (len < 0 || (size_t)len >= sizeof(json) || (size_t)len >= capacity)
    {
        return -1;
    }
    memcpy(buffer, json, (size_t)len + 1U);
    return len;
}
