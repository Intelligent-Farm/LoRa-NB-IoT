/**
 * @file    lora_protocol.c
 * @brief   亿佰特 E22-T AT 指令序列化、定点帧头编码与响应/数据帧解析实现（无硬件依赖）
 */
#include "lora_protocol.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  安全格式化 AT 指令到输出缓冲区
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（含末尾 `\0`）
 * @param[in]  fmt  printf 风格格式字符串
 * @param[in]  ...  可变参数列表
 * @return 写入的字符数（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
static int lora_proto_format(char *buf, size_t size, const char *fmt, ...)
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
 * @brief  判断字节是否为空白或行分隔符（空格、`\t`、`\r`、`\n`）
 * @param[in] ch 待判定字节
 * @retval 1 空白字符
 * @retval 0 非空白字符
 */
static int lora_is_space_byte(uint8_t ch)
{
    return (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n');
}

/**
 * @brief  校验二值使能开关枚举是否合法
 * @param[in] enable 待校验开关枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_enable(lora_enable_t enable)
{
    return (enable == LORA_DISABLE || enable == LORA_ENABLE);
}

/**
 * @brief  校验发射功率档位枚举是否合法（0 ~ 3）
 * @param[in] tpower 待校验功率枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_tpower(lora_tpower_t tpower)
{
    return (tpower == LORA_TPOWER_MAX || tpower == LORA_TPOWER_HIGH ||
            tpower == LORA_TPOWER_MID || tpower == LORA_TPOWER_LOW);
}

/**
 * @brief  校验发送方式枚举是否合法（透明 / 定点）
 * @param[in] tmode 待校验发送方式枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_tmode(lora_tmode_t tmode)
{
    return (tmode == LORA_TMODE_TT || tmode == LORA_TMODE_DT);
}

/**
 * @brief  校验 E22-400/900 空中速率枚举是否合法（2.4K ~ 62.5K）
 * @param[in] wlrate 待校验空中速率枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_wlrate(lora_wlrate_t wlrate)
{
    return (wlrate == LORA_WLRATE_2K4 || wlrate == LORA_WLRATE_4K8 ||
            wlrate == LORA_WLRATE_9K6 || wlrate == LORA_WLRATE_19K2 ||
            wlrate == LORA_WLRATE_38K4 || wlrate == LORA_WLRATE_62K5);
}

/**
 * @brief  校验串口分包长度枚举是否合法（0 ~ 3）
 * @param[in] packet_len 待校验分包长度枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_packet(lora_packet_t packet_len)
{
    return (packet_len == LORA_PACKET_240B || packet_len == LORA_PACKET_128B ||
            packet_len == LORA_PACKET_64B || packet_len == LORA_PACKET_32B);
}

/**
 * @brief  校验串口波特率与校验位枚举值是否合法
 * @param[in] baudrate 串口波特率枚举
 * @param[in] parity   串口校验位枚举
 * @retval 1 均合法
 * @retval 0 存在非法值
 */
static int lora_is_valid_uart(lora_uartrate_t baudrate, lora_uartpari_t parity)
{
    if ((unsigned int)baudrate > (unsigned int)LORA_UARTRATE_115200BPS)
    {
        return 0;
    }
    return (parity == LORA_UARTPARI_NONE || parity == LORA_UARTPARI_ODD ||
            parity == LORA_UARTPARI_EVEN);
}

/**
 * @brief  按 `'|'` 分隔的多候选子串检查响应帧是否包含任一期望子串
 * @param[in] frame        模块返回帧字符串
 * @param[in] expected_ack 期望匹配的子串或 `'|'` 分隔的多候选子串
 * @retval 1 匹配到任一非空候选子串
 * @retval 0 未匹配
 */
static int lora_match_any_token(const char *frame, const char *expected_ack)
{
    const char *p = expected_ack;
    size_t frame_len = strlen(frame);

    while (*p != '\0')
    {
        const char *sep = strchr(p, '|');
        size_t tok_len = (sep != NULL) ? (size_t)(sep - p) : strlen(p);

        if (tok_len > 0U && tok_len <= frame_len)
        {
            size_t i;
            for (i = 0U; i + tok_len <= frame_len; i++)
            {
                if (memcmp(frame + i, p, tok_len) == 0)
                {
                    return 1;
                }
            }
        }

        if (sep == NULL)
        {
            break;
        }
        p = sep + 1;
    }

    return 0;
}

/**
 * @brief  检查帧中是否存在错误应答（E22-T 的 `"=ERR"` 或独立 `"ERROR"` 行）
 * @param[in] frame 模块返回帧字符串
 * @retval 1 存在错误应答
 * @retval 0 未发现错误应答
 */
static int lora_has_error_line(const char *frame)
{
    const char *p = frame;

    if (strstr(frame, "=ERR") != NULL)
    {
        return 1;
    }

    while (*p != '\0')
    {
        size_t len = strcspn(p, "\r\n");
        const char *start = p;
        size_t trimmed = len;

        while (trimmed > 0U && (start[0] == ' ' || start[0] == '\t'))
        {
            start++;
            trimmed--;
        }
        while (trimmed > 0U && (start[trimmed - 1U] == ' ' || start[trimmed - 1U] == '\t'))
        {
            trimmed--;
        }

        if (trimmed == 5U && memcmp(start, "ERROR", 5U) == 0)
        {
            return 1;
        }

        p += len;
        p += strspn(p, "\r\n");
    }

    return 0;
}

/* ==================== AT 指令序列化 ==================== */

int lora_proto_build_devtype_query(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+DEVTYPE=?");
}

int lora_proto_build_fwcode_query(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+FWCODE=?");
}

int lora_proto_build_sw_reset(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+RESET");
}

int lora_proto_build_default(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+DEFAULT");
}

int lora_proto_build_addr(uint16_t addr, char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+ADDR=%u", (unsigned int)addr);
}

int lora_proto_build_netid(uint8_t netid, char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+NETID=%u", (unsigned int)netid);
}

int lora_proto_build_channel(uint8_t channel, char *buf, size_t size)
{
    if (channel > LORA_CHANNEL_MAX)
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+CHANNEL=%u", (unsigned int)channel);
}

int lora_proto_build_rate(lora_wlrate_t wlrate, char *buf, size_t size)
{
    if (!lora_is_valid_wlrate(wlrate))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+RATE=%d", (int)wlrate);
}

int lora_proto_build_power(lora_tpower_t tpower, char *buf, size_t size)
{
    if (!lora_is_valid_tpower(tpower))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+POWER=%d", (int)tpower);
}

int lora_proto_build_trans(lora_tmode_t tmode, char *buf, size_t size)
{
    if (!lora_is_valid_tmode(tmode))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+TRANS=%d", (int)tmode);
}

int lora_proto_build_packet(lora_packet_t packet_len, char *buf, size_t size)
{
    if (!lora_is_valid_packet(packet_len))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+PACKET=%d", (int)packet_len);
}

int lora_proto_build_lbt(lora_enable_t enable, char *buf, size_t size)
{
    if (!lora_is_valid_enable(enable))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+LBT=%d", (int)enable);
}

int lora_proto_build_drssi(lora_enable_t enable, char *buf, size_t size)
{
    if (!lora_is_valid_enable(enable))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+DRSSI=%d", (int)enable);
}

int lora_proto_build_router(lora_enable_t enable, char *buf, size_t size)
{
    if (!lora_is_valid_enable(enable))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+ROUTER=%d", (int)enable);
}

int lora_proto_build_uart(lora_uartrate_t baudrate, lora_uartpari_t parity, char *buf, size_t size)
{
    if (!lora_is_valid_uart(baudrate, parity))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+UART=%d,%d", (int)baudrate, (int)parity);
}

int lora_proto_build_directed_header(uint16_t dst_addr, uint8_t dst_channel,
                                     uint8_t out_hdr[LORA_DIRECTED_HDR_LEN])
{
    if (out_hdr == NULL || dst_channel > LORA_CHANNEL_MAX)
    {
        return 0;
    }

    out_hdr[0] = (uint8_t)((dst_addr >> 8) & 0xFFU);
    out_hdr[1] = (uint8_t)(dst_addr & 0xFFU);
    out_hdr[2] = dst_channel;
    return 1;
}

uint32_t lora_proto_uartrate_to_bps(lora_uartrate_t baudrate)
{
    static const uint32_t k_bps_table[8] = {
        1200UL, 2400UL, 4800UL, 9600UL,
        19200UL, 38400UL, 57600UL, 115200UL};

    if ((unsigned int)baudrate > (unsigned int)LORA_UARTRATE_115200BPS)
    {
        return 0UL;
    }
    return k_bps_table[(unsigned int)baudrate];
}

int lora_proto_validate_config(const lora_config_t *cfg)
{
    if (cfg == NULL)
    {
        return 0;
    }
    return (cfg->channel <= LORA_CHANNEL_MAX &&
            lora_is_valid_wlrate(cfg->wlrate) &&
            lora_is_valid_tpower(cfg->tpower) &&
            lora_is_valid_tmode(cfg->tmode) &&
            lora_is_valid_packet(cfg->packet_len) &&
            lora_is_valid_enable(cfg->lbt) &&
            lora_is_valid_enable(cfg->drssi) &&
            lora_is_valid_enable(cfg->router) &&
            lora_is_valid_uart(cfg->uartrate, cfg->uartpari));
}

/* ==================== AT 响应与数据帧反序列化 ==================== */

lora_resp_status_t lora_proto_parse_ack(const char *frame, const char *expected_ack)
{
    if (frame == NULL || expected_ack == NULL || expected_ack[0] == '\0')
    {
        return LORA_RESP_IGNORE;
    }
    if (lora_match_any_token(frame, expected_ack))
    {
        return LORA_RESP_MATCH;
    }
    if (lora_has_error_line(frame))
    {
        return LORA_RESP_ERROR;
    }
    return LORA_RESP_IGNORE;
}

int lora_proto_extract_json_frame(const uint8_t *raw, size_t raw_len,
                                  const char **out_start, size_t *out_len)
{
    const uint8_t *start;
    size_t len;

    if (raw == NULL || out_start == NULL || out_len == NULL)
    {
        return 0;
    }

    start = raw;
    len = raw_len;

    /* 去除首尾空白与传输分隔符，不计入协议正文长度上限 */
    while (len > 0U && lora_is_space_byte(start[0]))
    {
        start++;
        len--;
    }
    while (len > 0U && lora_is_space_byte(start[len - 1U]))
    {
        len--;
    }

    /* 静默过滤空帧或非 '{' 起始的串口杂波/毛刺字节 */
    if (len == 0U || start[0] != '{')
    {
        return 0;
    }

    *out_start = (const char *)start;
    *out_len = len;
    return 1;
}
