/**
 * @file    lora_protocol.c
 * @brief   ATK-LORA-01 AT 指令序列化与响应/透传帧反序列化实现（无硬件依赖）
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
 * @brief  校验发射功率枚举值是否合法
 * @param[in] tpower 待校验发射功率枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_tpower(lora_tpower_t tpower)
{
    return (tpower == LORA_TPOWER_11DBM || tpower == LORA_TPOWER_14DBM ||
            tpower == LORA_TPOWER_17DBM || tpower == LORA_TPOWER_20DBM);
}

/**
 * @brief  校验工作模式枚举值是否合法
 * @param[in] workmode 待校验工作模式枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_workmode(lora_workmode_t workmode)
{
    return (workmode == LORA_WORKMODE_NORMAL || workmode == LORA_WORKMODE_WAKEUP ||
            workmode == LORA_WORKMODE_LOWPOWER || workmode == LORA_WORKMODE_SIGNAL);
}

/**
 * @brief  校验发送模式枚举值是否合法
 * @param[in] tmode 待校验发送模式枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_tmode(lora_tmode_t tmode)
{
    return (tmode == LORA_TMODE_TT || tmode == LORA_TMODE_DT);
}

/**
 * @brief  校验空中速率枚举值是否合法（允许 1.2K ~ 19.2K）
 * @param[in] wlrate 待校验空中速率枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_wlrate(lora_wlrate_t wlrate)
{
    return (wlrate == LORA_WLRATE_1K2 || wlrate == LORA_WLRATE_2K4 ||
            wlrate == LORA_WLRATE_4K8 || wlrate == LORA_WLRATE_9K6 ||
            wlrate == LORA_WLRATE_19K2);
}

/**
 * @brief  校验休眠时间枚举值是否合法
 * @param[in] wltime 待校验休眠时间枚举
 * @retval 1 合法
 * @retval 0 非法
 */
static int lora_is_valid_wltime(lora_wltime_t wltime)
{
    return (wltime == LORA_WLTIME_1S || wltime == LORA_WLTIME_2S);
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
    return (parity == LORA_UARTPARI_NONE || parity == LORA_UARTPARI_EVEN ||
            parity == LORA_UARTPARI_ODD);
}

/**
 * @brief  检查帧中是否存在独立错误应答行（`"ERROR"` / `"+CME ERROR:"` / `"+CMS ERROR:"`）
 * @param[in] frame 模块返回帧字符串
 * @retval 1 存在错误应答行
 * @retval 0 未发现错误应答行
 */
static int lora_has_error_line(const char *frame)
{
    const char *p = frame;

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

        if ((trimmed == 5U && memcmp(start, "ERROR", 5U) == 0) ||
            (trimmed >= 11U && memcmp(start, "+CME ERROR:", 11U) == 0) ||
            (trimmed >= 11U && memcmp(start, "+CMS ERROR:", 11U) == 0))
        {
            return 1;
        }

        p += len;
        p += strspn(p, "\r\n");
    }

    return 0;
}

/* ==================== AT 指令序列化 ==================== */

int lora_proto_build_at_test(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT");
}

int lora_proto_build_echo(lora_enable_t enable, char *buf, size_t size)
{
    if (enable != LORA_DISABLE && enable != LORA_ENABLE)
    {
        return -1;
    }
    return lora_proto_format(buf, size, "ATE%d", (int)enable);
}

int lora_proto_build_sw_reset(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+RESET");
}

int lora_proto_build_flash(lora_enable_t enable, char *buf, size_t size)
{
    if (enable != LORA_DISABLE && enable != LORA_ENABLE)
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+FLASH=%d", (int)enable);
}

int lora_proto_build_default(char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+DEFAULT");
}

int lora_proto_build_addr(uint16_t addr, char *buf, size_t size)
{
    return lora_proto_format(buf, size, "AT+ADDR=%02X,%02X",
                             (unsigned int)((addr >> 8) & 0xFFU),
                             (unsigned int)(addr & 0xFFU));
}

int lora_proto_build_tpower(lora_tpower_t tpower, char *buf, size_t size)
{
    if (!lora_is_valid_tpower(tpower))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+TPOWER=%d", (int)tpower);
}

int lora_proto_build_workmode(lora_workmode_t workmode, char *buf, size_t size)
{
    if (!lora_is_valid_workmode(workmode))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+CWMODE=%d", (int)workmode);
}

int lora_proto_build_tmode(lora_tmode_t tmode, char *buf, size_t size)
{
    if (!lora_is_valid_tmode(tmode))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+TMODE=%d", (int)tmode);
}

int lora_proto_build_wlrate_channel(lora_wlrate_t wlrate, uint8_t channel, char *buf, size_t size)
{
    if (!lora_is_valid_wlrate(wlrate) || channel > LORA_CHANNEL_MAX)
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+WLRATE=%u,%d", (unsigned int)channel, (int)wlrate);
}

int lora_proto_build_wltime(lora_wltime_t wltime, char *buf, size_t size)
{
    if (!lora_is_valid_wltime(wltime))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+WLTIME=%d", (int)wltime);
}

int lora_proto_build_uart(lora_uartrate_t baudrate, lora_uartpari_t parity, char *buf, size_t size)
{
    if (!lora_is_valid_uart(baudrate, parity))
    {
        return -1;
    }
    return lora_proto_format(buf, size, "AT+UART=%d,%d", (int)baudrate, (int)parity);
}

int lora_proto_validate_config(const lora_config_t *cfg)
{
    if (cfg == NULL)
    {
        return 0;
    }
    return (lora_is_valid_wlrate(cfg->wlrate) &&
            cfg->channel <= LORA_CHANNEL_MAX &&
            lora_is_valid_tpower(cfg->tpower) &&
            lora_is_valid_workmode(cfg->workmode) &&
            lora_is_valid_tmode(cfg->tmode) &&
            lora_is_valid_wltime(cfg->wltime) &&
            lora_is_valid_uart(cfg->uartrate, cfg->uartpari));
}

/* ==================== AT 响应与透传帧反序列化 ==================== */

lora_resp_status_t lora_proto_parse_ack(const char *frame, const char *expected_ack)
{
    if (frame == NULL || expected_ack == NULL || expected_ack[0] == '\0')
    {
        return LORA_RESP_IGNORE;
    }
    if (strstr(frame, expected_ack) != NULL)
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
