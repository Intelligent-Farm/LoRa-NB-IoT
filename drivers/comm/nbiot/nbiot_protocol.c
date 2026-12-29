/**
 * @file    nbiot_protocol.c
 * @brief   GA7 NB-IoT AT 指令序列化与响应/URC 反序列化实现（无硬件依赖）
 */
#include "nbiot_protocol.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* 单行 AT 状态/响应行解析临时缓冲长度（用于阻断 sscanf 跨行越界） */
#define NBIOT_STATUS_LINE_BUF_SIZE 96U

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  安全格式化 AT 指令到输出缓冲区
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（含末尾 `\0`）
 * @param[in]  fmt  printf 风格格式字符串
 * @param[in]  ...  可变参数列表
 * @return 写入的字符数（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
static int nbiot_proto_format(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    int len;

    if (buf == NULL || size == 0U || fmt == NULL)
    {
        return -1;
    }

    va_start(ap, fmt);
    len = vsnprintf(buf, size, fmt, ap);
    va_end(ap);

    if (len < 0 || (size_t)len >= size)
    {
        buf[0] = '\0';
        return -1;
    }

    return len;
}

/**
 * @brief  检查字符串是否不含 `\r`/`\n`（可选禁止双引号，防止破坏 AT 引号定界）
 * @param[in] s            待检查字符串指针
 * @param[in] forbid_quote 非 0 时同时禁止出现双引号 `"`
 * @retval 1 字符串安全合法
 * @retval 0 字符串为空或包含非法字符
 */
static int nbiot_is_safe_at_str(const char *s, int forbid_quote)
{
    if (s == NULL)
    {
        return 0;
    }

    while (*s != '\0')
    {
        if (*s == '\r' || *s == '\n' || (forbid_quote && *s == '"'))
        {
            return 0;
        }
        s++;
    }
    return 1;
}

/**
 * @brief  检查字符串是否为合法的非空偶数长度十六进制串
 * @param[in] s 待检查字符串指针
 * @retval 1 合法十六进制串
 * @retval 0 非法、为空或长度为奇数
 */
static int nbiot_is_valid_hex_str(const char *s)
{
    size_t len = 0U;

    if (s == NULL || s[0] == '\0')
    {
        return 0;
    }

    while (s[len] != '\0')
    {
        char ch = s[len];
        int is_hex = ((ch >= '0' && ch <= '9') ||
                      (ch >= 'a' && ch <= 'f') ||
                      (ch >= 'A' && ch <= 'F'));
        if (!is_hex)
        {
            return 0;
        }
        len++;
    }

    return ((len & 1U) == 0U);
}

/**
 * @brief  逐行切分帧并裁剪每行首尾空格与制表符
 * @param[in,out] cursor    帧扫描游标指针（函数返回时推进至本行末尾）
 * @param[out]    out_start 裁剪后有效行起始指针输出
 * @param[out]    out_len   裁剪后有效行长度输出
 * @retval 1 成功提取一行
 * @retval 0 已到达帧尾或游标为空
 */
static int nbiot_next_trimmed_line(const char **cursor, const char **out_start, size_t *out_len)
{
    const char *p;
    size_t raw_len;
    const char *start;
    size_t len;

    if (cursor == NULL || *cursor == NULL)
    {
        return 0;
    }

    p = *cursor;
    while (*p == '\r' || *p == '\n')
    {
        p++;
    }
    if (*p == '\0')
    {
        *cursor = p;
        return 0;
    }

    raw_len = strcspn(p, "\r\n");
    *cursor = p + raw_len;

    start = p;
    len = raw_len;
    while (len > 0U && (start[0] == ' ' || start[0] == '\t'))
    {
        start++;
        len--;
    }
    while (len > 0U && (start[len - 1U] == ' ' || start[len - 1U] == '\t'))
    {
        len--;
    }

    *out_start = start;
    *out_len = len;
    return 1;
}

/**
 * @brief  判断指定行是否为异步 MQTT URC（避免在 URC 负载中误匹配 AT 应答）
 * @param[in] line 行起始指针
 * @param[in] len  行有效长度
 * @retval 1 为 `+ECMTRECV:` 或 `+ECMTSTAT:` 推送行
 * @retval 0 非 MQTT URC 行
 */
static int nbiot_is_mqtt_urc_line(const char *line, size_t len)
{
    return ((len >= 10U && memcmp(line, "+ECMTRECV:", 10U) == 0) ||
            (len >= 10U && memcmp(line, "+ECMTSTAT:", 10U) == 0));
}

/**
 * @brief  在定长内存片段内搜索指定子串（防止跨行越界）
 * @param[in] haystack     被搜索缓冲区起始指针
 * @param[in] haystack_len 被搜索缓冲区字节长度
 * @param[in] needle       目标子串指针
 * @param[in] needle_len   目标子串字节长度
 * @retval 1 包含目标子串
 * @retval 0 未找到或长度非法
 */
static int nbiot_mem_contains(const char *haystack, size_t haystack_len,
                              const char *needle, size_t needle_len)
{
    size_t i;

    if (needle_len == 0U || needle_len > haystack_len)
    {
        return 0;
    }

    for (i = 0U; i <= haystack_len - needle_len; i++)
    {
        if (memcmp(haystack + i, needle, needle_len) == 0)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  从帧游标处查找下一条以 prefix 开头的独立行并拷贝至单行缓冲区
 * @param[in,out] cursor   帧扫描游标指针
 * @param[in]     prefix   目标行前缀字符串
 * @param[out]    line_buf 单行输出缓冲区（以 `\0` 结尾）
 * @param[in]     buf_size 单行输出缓冲区容量（字节）
 * @retval 1 找到匹配行并拷贝完成
 * @retval 0 无更多匹配行
 * @note   拷贝到单行 `\0` 结尾缓冲区可保证 sscanf 不会跨 `\r\n` 越界读取下一行
 */
static int nbiot_next_prefixed_line(const char **cursor, const char *prefix,
                                    char *line_buf, size_t buf_size)
{
    const char *start;
    size_t len;
    size_t prefix_len = strlen(prefix);

    while (nbiot_next_trimmed_line(cursor, &start, &len))
    {
        if (len >= prefix_len && memcmp(start, prefix, prefix_len) == 0)
        {
            if (len >= buf_size)
            {
                continue;
            }
            memcpy(line_buf, start, len);
            line_buf[len] = '\0';
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  判断公历年份是否为闰年
 * @param[in] year 四位公历年份
 * @retval 1 闰年
 * @retval 0 平年
 */
static int nbiot_is_leap_year(uint16_t year)
{
    return ((year % 4U == 0U && year % 100U != 0U) || (year % 400U == 0U));
}

/**
 * @brief  获取指定公历年月的总天数
 * @param[in] year  四位公历年份
 * @param[in] month 月份（1 ~ 12）
 * @return 该月天数（28 ~ 31）；月份越界时返回 0
 */
static uint8_t nbiot_days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t k_month_days[12] = {
        31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U};

    if (month < 1U || month > 12U)
    {
        return 0U;
    }
    if (month == 2U && nbiot_is_leap_year(year))
    {
        return 29U;
    }
    return k_month_days[month - 1U];
}

/**
 * @brief  校验日期时间结构体各字段是否合法
 * @param[in] dt 日期时间结构体指针
 * @retval 1 日期时间合法
 * @retval 0 指针为空或存在越界字段
 */
static int nbiot_validate_datetime(const nbiot_datetime_t *dt)
{
    uint8_t max_day;

    if (dt == NULL || dt->year < 1970U || dt->year > 9999U ||
        dt->month < 1U || dt->month > 12U)
    {
        return 0;
    }
    max_day = nbiot_days_in_month(dt->year, dt->month);
    if (dt->day < 1U || dt->day > max_day ||
        dt->hour > 23U || dt->minute > 59U || dt->second > 59U)
    {
        return 0;
    }
    return 1;
}

/* ==================== AT 指令序列化 ==================== */

int nbiot_proto_escape_json(char *dst, size_t dst_len, const char *src)
{
    size_t n = 0U;

    if (dst == NULL || src == NULL || dst_len == 0U)
    {
        return -1;
    }

    while (*src != '\0')
    {
        size_t need = (*src == '\\' || *src == '"') ? 2U : 1U;
        if (n + need >= dst_len)
        {
            dst[0] = '\0';
            return -1;
        }
        if (*src == '\\' || *src == '"')
        {
            dst[n++] = '\\';
        }
        dst[n++] = *src;
        src++;
    }
    dst[n] = '\0';
    return (int)n;
}

int nbiot_proto_build_echo(nbiot_enable_t enable, char *buf, size_t size)
{
    if (enable != NBIOT_DISABLE && enable != NBIOT_ENABLE)
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "ATE%d", (int)enable);
}

int nbiot_proto_build_mqtt_keepalive(uint8_t socket_id, uint16_t keepalive_s,
                                     char *buf, size_t size)
{
    if (keepalive_s > 3600U)
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTCFG=\"keepalive\",%u,%u",
                              (unsigned int)socket_id, (unsigned int)keepalive_s);
}

int nbiot_proto_build_mqtt_open(uint8_t socket_id, const char *host, uint16_t port,
                                char *buf, size_t size)
{
    if (host == NULL || host[0] == '\0' || port == 0U || !nbiot_is_safe_at_str(host, 1))
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTOPEN=%u,\"%s\",%u",
                              (unsigned int)socket_id, host, (unsigned int)port);
}

int nbiot_proto_build_mqtt_connect(uint8_t socket_id, const char *clientid,
                                   const char *username, const char *password,
                                   char *buf, size_t size)
{
    if (clientid == NULL || clientid[0] == '\0' || username == NULL || password == NULL ||
        !nbiot_is_safe_at_str(clientid, 1) ||
        !nbiot_is_safe_at_str(username, 1) ||
        !nbiot_is_safe_at_str(password, 1))
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTCONN=%u,\"%s\",\"%s\",\"%s\"",
                              (unsigned int)socket_id, clientid, username, password);
}

int nbiot_proto_build_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                                     const char *topic, uint8_t qos,
                                     char *buf, size_t size)
{
    if (topic == NULL || topic[0] == '\0' || qos > 2U || !nbiot_is_safe_at_str(topic, 1))
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTSUB=%u,%u,\"%s\",%u",
                              (unsigned int)socket_id, (unsigned int)msgid,
                              topic, (unsigned int)qos);
}

int nbiot_proto_build_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                                   uint8_t qos, uint8_t retain,
                                   const char *topic, const char *payload,
                                   char *buf, size_t size)
{
    /* GA7 支持直接在引号负载内传输原始 JSON 双引号，但仍需禁止 CR/LF 破坏 AT 帧边界 */
    if (topic == NULL || topic[0] == '\0' || payload == NULL || qos > 2U || retain > 1U ||
        !nbiot_is_safe_at_str(topic, 1) || !nbiot_is_safe_at_str(payload, 0))
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTPUB=%u,%u,%u,%u,\"%s\",\"%s\"",
                              (unsigned int)socket_id, (unsigned int)msgid,
                              (unsigned int)qos, (unsigned int)retain,
                              topic, payload);
}

int nbiot_proto_build_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                                       uint8_t qos, uint8_t retain,
                                       const char *topic, const char *payload_hex,
                                       char *buf, size_t size)
{
    if (topic == NULL || topic[0] == '\0' || qos > 2U || retain > 1U ||
        !nbiot_is_safe_at_str(topic, 1) || !nbiot_is_valid_hex_str(payload_hex))
    {
        return -1;
    }
    return nbiot_proto_format(buf, size, "AT+ECMTPUB=%u,%u,%u,%u,\"%s\",%s",
                              (unsigned int)socket_id, (unsigned int)msgid,
                              (unsigned int)qos, (unsigned int)retain,
                              topic, payload_hex);
}

int nbiot_proto_build_mqtt_close(uint8_t socket_id, char *buf, size_t size)
{
    return nbiot_proto_format(buf, size, "AT+ECMTCLOSE=%u", (unsigned int)socket_id);
}

/* ==================== AT 响应与 URC 反序列化 ==================== */

int nbiot_proto_has_ok(const char *frame)
{
    const char *cursor = frame;
    const char *line;
    size_t len;

    if (frame == NULL)
    {
        return 0;
    }

    while (nbiot_next_trimmed_line(&cursor, &line, &len))
    {
        if (len == 2U && memcmp(line, "OK", 2U) == 0)
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_has_error(const char *frame)
{
    const char *cursor = frame;
    const char *line;
    size_t len;

    if (frame == NULL)
    {
        return 0;
    }

    while (nbiot_next_trimmed_line(&cursor, &line, &len))
    {
        if ((len == 5U && memcmp(line, "ERROR", 5U) == 0) ||
            (len >= 11U && memcmp(line, "+CME ERROR:", 11U) == 0) ||
            (len >= 11U && memcmp(line, "+CMS ERROR:", 11U) == 0))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_has_token(const char *frame, const char *token)
{
    const char *cursor = frame;
    const char *line;
    size_t len;
    size_t token_len;

    if (frame == NULL || token == NULL || token[0] == '\0')
    {
        return 0;
    }

    /* "OK" 使用整行精确匹配，避免误把普通文本/URC 中的 "OK" 子串判作命令成功 */
    if (strcmp(token, "OK") == 0)
    {
        return nbiot_proto_has_ok(frame);
    }

    token_len = strlen(token);
    while (nbiot_next_trimmed_line(&cursor, &line, &len))
    {
        if (nbiot_is_mqtt_urc_line(line, len))
        {
            continue;
        }
        if (nbiot_mem_contains(line, len, token, token_len))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_parse_csq(const char *frame, nbiot_csq_t *out_csq)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    int rssi;
    int ber;

    if (frame == NULL || out_csq == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+CSQ:", line, sizeof(line)))
    {
        if (sscanf(line, "+CSQ: %d,%d", &rssi, &ber) == 2 &&
            ((rssi >= 0 && rssi <= 31) || rssi == 99) &&
            ((ber >= 0 && ber <= 7) || ber == 99))
        {
            out_csq->rssi = rssi;
            out_csq->ber = ber;
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_parse_creg(const char *frame, nbiot_creg_stat_t *out_stat)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    int n;
    int reg;

    if (frame == NULL || out_stat == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+CREG:", line, sizeof(line)))
    {
        if (sscanf(line, "+CREG: %d,%d", &n, &reg) == 2 &&
            reg >= (int)NBIOT_CREG_NOT_REGISTERED &&
            reg <= (int)NBIOT_CREG_REGISTERED_HOME_NBIOT)
        {
            *out_stat = (nbiot_creg_stat_t)reg;
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_parse_cgatt(const char *frame, uint8_t *out_attached)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    int state;

    if (frame == NULL || out_attached == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+CGATT:", line, sizeof(line)))
    {
        if (sscanf(line, "+CGATT: %d", &state) == 1 && (state == 0 || state == 1))
        {
            *out_attached = (uint8_t)state;
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_parse_cclk(const char *frame, nbiot_datetime_t *out_dt)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];

    if (frame == NULL || out_dt == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+CCLK:", line, sizeof(line)))
    {
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
        int tz = 0;
        char sign = '+';
        int parsed;
        int full_year;
        nbiot_datetime_t dt;

        /* 兼容带双引号与不带双引号两种模块返回格式 */
        parsed = sscanf(line, "+CCLK: \"%d/%d/%d,%d:%d:%d%c%d\"",
                        &year, &month, &day, &hour, &minute, &second, &sign, &tz);
        if (parsed < 6)
        {
            parsed = sscanf(line, "+CCLK: %d/%d/%d,%d:%d:%d%c%d",
                            &year, &month, &day, &hour, &minute, &second, &sign, &tz);
        }
        if (parsed < 6)
        {
            continue;
        }

        if (year < 0 || month < 1 || month > 12 || day < 1 || day > 31 ||
            hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
            second < 0 || second > 59)
        {
            continue;
        }

        full_year = (year < 100) ? (2000 + year) : year;
        if (full_year < 1970 || full_year > 9999)
        {
            continue;
        }

        if (parsed < 8 || (sign != '+' && sign != '-') || tz < 0 || tz > 96)
        {
            sign = '+';
            tz = 0;
        }

        dt.year = (uint16_t)full_year;
        dt.month = (uint8_t)month;
        dt.day = (uint8_t)day;
        dt.hour = (uint8_t)hour;
        dt.minute = (uint8_t)minute;
        dt.second = (uint8_t)second;
        dt.tz_sign = sign;
        dt.tz_quarter_hours = (uint8_t)tz;

        if (!nbiot_validate_datetime(&dt))
        {
            continue;
        }

        *out_dt = dt;
        return 1;
    }

    return 0;
}

int nbiot_proto_datetime_to_unix(const nbiot_datetime_t *dt, uint32_t *out_timestamp)
{
    uint64_t days = 0ULL;
    uint64_t total_sec;
    uint16_t y;
    uint8_t m;

    /* 32 位无符号时间戳上限为 2106-02-07 06:28:15，提前拦截避免长循环与回绕溢出 */
    if (out_timestamp == NULL || !nbiot_validate_datetime(dt) || dt->year > 2106U)
    {
        return 0;
    }

    /* 1. 累加自 1970 年起的整年天数 */
    for (y = 1970U; y < dt->year; y++)
    {
        days += nbiot_is_leap_year(y) ? 366ULL : 365ULL;
    }

    /* 2. 累加当年已过整月天数 */
    for (m = 1U; m < dt->month; m++)
    {
        days += (uint64_t)nbiot_days_in_month(dt->year, m);
    }

    /* 3. 加上当月已过天数并换算总秒数（保持本地时间基准，不扣除时区偏移） */
    days += (uint64_t)(dt->day - 1U);
    total_sec = days * 86400ULL +
                (uint64_t)dt->hour * 3600ULL +
                (uint64_t)dt->minute * 60ULL +
                (uint64_t)dt->second;

    if (total_sec > 0xFFFFFFFFULL)
    {
        return 0;
    }

    *out_timestamp = (uint32_t)total_sec;
    return 1;
}

/**
 * @brief  解析单行 `+ECMTOPEN` 响应记录
 * @param[in]  line    单行响应字符串
 * @param[out] out_res 打开结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 格式不匹配
 */
static int nbiot_parse_mqtt_open_line(const char *line, nbiot_mqtt_open_res_t *out_res)
{
    int id;
    int res;

    if (sscanf(line, "+ECMTOPEN: %d,%d", &id, &res) != 2)
    {
        return 0;
    }

    out_res->socket_id = id;
    out_res->result = res;
    return 1;
}

int nbiot_proto_parse_mqtt_open(const char *frame, nbiot_mqtt_open_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTOPEN:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_open_line(line, out_res))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_find_mqtt_open(const char *frame, uint8_t socket_id,
                               nbiot_mqtt_open_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    nbiot_mqtt_open_res_t res;

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTOPEN:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_open_line(line, &res) && res.socket_id == (int)socket_id)
        {
            *out_res = res;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  解析单行 `+ECMTCONN` 响应记录
 * @param[in]  line    单行响应字符串
 * @param[out] out_res 连接结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 格式不匹配
 */
static int nbiot_parse_mqtt_connect_line(const char *line, nbiot_mqtt_conn_res_t *out_res)
{
    int id;
    int res;
    int connack = -1;
    int fields;

    fields = sscanf(line, "+ECMTCONN: %d,%d,%d", &id, &res, &connack);
    if (fields < 2)
    {
        return 0;
    }

    out_res->socket_id = id;
    out_res->result = res;
    out_res->connack = connack;
    out_res->has_connack = (fields == 3) ? 1U : 0U;
    return 1;
}

int nbiot_proto_parse_mqtt_connect(const char *frame, nbiot_mqtt_conn_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTCONN:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_connect_line(line, out_res))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_find_mqtt_connect(const char *frame, uint8_t socket_id,
                                  nbiot_mqtt_conn_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    nbiot_mqtt_conn_res_t res;

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTCONN:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_connect_line(line, &res) && res.socket_id == (int)socket_id)
        {
            *out_res = res;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  解析单行 `+ECMTSUB` 响应记录
 * @param[in]  line    单行响应字符串
 * @param[out] out_res 订阅结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 格式不匹配
 */
static int nbiot_parse_mqtt_subscribe_line(const char *line, nbiot_mqtt_sub_res_t *out_res)
{
    int id;
    int mid;
    int res;
    int granted_qos = -1;
    int fields;

    fields = sscanf(line, "+ECMTSUB: %d,%d,%d,%d", &id, &mid, &res, &granted_qos);
    if (fields < 3)
    {
        return 0;
    }

    out_res->socket_id = id;
    out_res->msgid = mid;
    out_res->result = res;
    out_res->granted_qos = granted_qos;
    out_res->has_granted_qos = (fields == 4) ? 1U : 0U;
    return 1;
}

int nbiot_proto_parse_mqtt_subscribe(const char *frame, nbiot_mqtt_sub_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTSUB:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_subscribe_line(line, out_res))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_find_mqtt_subscribe(const char *frame, uint8_t socket_id, uint16_t msgid,
                                    nbiot_mqtt_sub_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    nbiot_mqtt_sub_res_t res;

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTSUB:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_subscribe_line(line, &res) &&
            res.socket_id == (int)socket_id &&
            res.msgid == (int)msgid)
        {
            *out_res = res;
            return 1;
        }
    }
    return 0;
}

/**
 * @brief  解析单行 `+ECMTPUB` 响应记录
 * @param[in]  line    单行响应字符串
 * @param[out] out_res 发布结果结构体输出指针
 * @retval 1 解析成功
 * @retval 0 格式不匹配
 */
static int nbiot_parse_mqtt_publish_line(const char *line, nbiot_mqtt_pub_res_t *out_res)
{
    int id;
    int mid;
    int res;

    if (sscanf(line, "+ECMTPUB: %d,%d,%d", &id, &mid, &res) < 3)
    {
        return 0;
    }

    out_res->socket_id = id;
    out_res->msgid = mid;
    out_res->result = res;
    return 1;
}

int nbiot_proto_parse_mqtt_publish(const char *frame, nbiot_mqtt_pub_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTPUB:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_publish_line(line, out_res))
        {
            return 1;
        }
    }
    return 0;
}

int nbiot_proto_find_mqtt_publish(const char *frame, uint8_t socket_id, uint16_t msgid,
                                  nbiot_mqtt_pub_res_t *out_res)
{
    const char *cursor = frame;
    char line[NBIOT_STATUS_LINE_BUF_SIZE];
    nbiot_mqtt_pub_res_t res;

    if (frame == NULL || out_res == NULL)
    {
        return 0;
    }

    while (nbiot_next_prefixed_line(&cursor, "+ECMTPUB:", line, sizeof(line)))
    {
        if (nbiot_parse_mqtt_publish_line(line, &res) &&
            res.socket_id == (int)socket_id &&
            res.msgid == (int)msgid)
        {
            *out_res = res;
            return 1;
        }
    }
    return 0;
}

uint8_t nbiot_proto_parse_mqtt_recv_line(const char *line, nbiot_mqtt_recv_t *out_recv)
{
    const char *payload_start;
    const char *line_end;
    size_t payload_len;
    int consumed = 0;
    int fields;
    int id = -1;
    int msgid = -1;
    char topic[NBIOT_TOPIC_MAX_LEN];

    if (line == NULL || out_recv == NULL)
    {
        return NBIOT_ERROR;
    }

    /* 限制数字宽度防止转换溢出，仅扫描消息头避免截断 JSON 引号 */
    fields = sscanf(line, "+ECMTRECV: %5d,%5d,\"%63[^\"\r\n]\",%n",
                    &id, &msgid, topic, &consumed);
    if (fields != 3 || consumed <= 0 || id < 0 || msgid < 0 || msgid > 65535)
    {
        return NBIOT_ERROR;
    }

    line_end = line + strcspn(line, "\r\n");
    payload_start = line + consumed;
    if (payload_start > line_end)
    {
        return NBIOT_ERROR;
    }

    payload_len = (size_t)(line_end - payload_start);
    if (payload_len > 0U && payload_start[0] == '"')
    {
        /* 兼容 ,"ON" 及带外层引号的 JSON，仅剥离首尾一对引号 */
        if (payload_len < 2U || payload_start[payload_len - 1U] != '"')
        {
            return NBIOT_ERROR;
        }
        payload_start++;
        payload_len -= 2U;
    }

    if (payload_len >= sizeof(out_recv->payload))
    {
        return NBIOT_ERROR;
    }

    out_recv->socket_id = id;
    out_recv->msgid = msgid;
    memcpy(out_recv->topic, topic, strlen(topic) + 1U);
    memcpy(out_recv->payload, payload_start, payload_len);
    out_recv->payload[payload_len] = '\0';
    return NBIOT_EOK;
}

int nbiot_proto_parse_mqtt_stat_line(const char *line, nbiot_mqtt_stat_t *out_stat)
{
    char single_line[NBIOT_STATUS_LINE_BUF_SIZE];
    size_t line_len;
    int stat_id = -1;
    int stat_err = 0;

    if (line == NULL || out_stat == NULL || strncmp(line, "+ECMTSTAT:", 10U) != 0)
    {
        return 0;
    }

    line_len = strcspn(line, "\r\n");
    if (line_len >= sizeof(single_line))
    {
        return 0;
    }
    memcpy(single_line, line, line_len);
    single_line[line_len] = '\0';

    if (sscanf(single_line, "+ECMTSTAT: %d,%d", &stat_id, &stat_err) != 2 || stat_id < 0)
    {
        return 0;
    }

    out_stat->socket_id = stat_id;
    out_stat->err_code = stat_err;
    return 1;
}

void nbiot_proto_scan_urc(const char *frame, const nbiot_urc_handlers_t *handlers, void *ctx)
{
    const char *line = frame;
    nbiot_mqtt_recv_t msg;
    nbiot_mqtt_stat_t stat;

    if (line == NULL || handlers == NULL)
    {
        return;
    }

    while (*line != '\0')
    {
        /* 仅匹配行首 URC，避免将负载正文内的字面文本误判为新推送 */
        if (strncmp(line, "+ECMTRECV:", 10U) == 0)
        {
            if (nbiot_proto_parse_mqtt_recv_line(line, &msg) == NBIOT_EOK)
            {
                if (handlers->on_mqtt_recv != NULL)
                {
                    handlers->on_mqtt_recv(&msg, ctx);
                }
            }
            else
            {
                if (handlers->on_mqtt_recv_error != NULL)
                {
                    handlers->on_mqtt_recv_error(ctx);
                }
            }
        }
        else if (strncmp(line, "+ECMTSTAT:", 10U) == 0)
        {
            if (nbiot_proto_parse_mqtt_stat_line(line, &stat) &&
                handlers->on_mqtt_stat != NULL)
            {
                handlers->on_mqtt_stat(&stat, ctx);
            }
        }

        line += strcspn(line, "\r\n");
        line += strspn(line, "\r\n");
    }
}
