/**
 * @file    proteus_stdio_fix.c
 * @brief   Proteus 8 CM3_STM32.DLL 兼容的轻量级 printf 格式化实现
 * @note    仅在 Proteus_Sim/scripts/build_firmware.py 构建仿真 HEX 时链接，不修改原工程源码。
 *          解决 Keil AC5 MicroLIB _printf_core 在 Proteus 8.17 中格式化较大十进制数
 *          （如端口 1883）时因 64 位 UMULL 指令仿真偏差导致栈越界 HardFault 的问题。
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

static void emit_ch(char *buf, size_t size, size_t *pos, char c)
{
    if (*pos + 1U < size)
        buf[*pos] = c;
    (*pos)++;
}

static void emit_str(char *buf, size_t size, size_t *pos, const char *s)
{
    if (!s) s = "(null)";
    while (*s) emit_ch(buf, size, pos, *s++);
}

static void emit_uint(char *buf, size_t size, size_t *pos, uint32_t v,
                      uint32_t base, int upper, int width, char pad)
{
    char tmp[16];
    int n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (v == 0U)
    {
        tmp[n++] = '0';
    }
    else
    {
        while (v > 0U && n < 15)
        {
            uint32_t q = v / base;
            uint32_t r = v - q * base;
            tmp[n++] = digits[r];
            v = q;
        }
    }
    while (n < width)
    {
        emit_ch(buf, size, pos, pad);
        width--;
    }
    while (n > 0)
    {
        emit_ch(buf, size, pos, tmp[--n]);
    }
}

static void emit_int(char *buf, size_t size, size_t *pos, int32_t v, int width, char pad)
{
    uint32_t u;
    if (v < 0)
    {
        emit_ch(buf, size, pos, '-');
        if (width > 0) width--;
        u = (uint32_t)(-(v + 1)) + 1U;
    }
    else
    {
        u = (uint32_t)v;
    }
    emit_uint(buf, size, pos, u, 10U, 0, width, pad);
}

static void emit_float(char *buf, size_t size, size_t *pos, double val, int prec)
{
    if (prec < 0) prec = 1;
    if (prec > 6) prec = 6;
    if (val < 0.0)
    {
        emit_ch(buf, size, pos, '-');
        val = -val;
    }
    uint32_t scale = 1U;
    for (int i = 0; i < prec; i++) scale *= 10U;
    uint32_t scaled = (uint32_t)(val * (double)scale + 0.5);
    uint32_t ipart = scaled / scale;
    uint32_t fpart = scaled - ipart * scale;
    emit_uint(buf, size, pos, ipart, 10U, 0, 0, ' ');
    if (prec > 0)
    {
        emit_ch(buf, size, pos, '.');
        emit_uint(buf, size, pos, fpart, 10U, 0, prec, '0');
    }
}

static int sim_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    size_t pos = 0U;
    if (!buf || size == 0U) return 0;

    while (*fmt)
    {
        if (*fmt != '%')
        {
            emit_ch(buf, size, &pos, *fmt++);
            continue;
        }
        fmt++;
        if (*fmt == '%')
        {
            emit_ch(buf, size, &pos, '%');
            fmt++;
            continue;
        }

        char pad = ' ';
        if (*fmt == '0') { pad = '0'; fmt++; }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9')
        {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

        int prec = -1;
        if (*fmt == '.')
        {
            fmt++;
            prec = 0;
            while (*fmt >= '0' && *fmt <= '9')
            {
                prec = prec * 10 + (*fmt - '0');
                fmt++;
            }
        }

        /* 长度修饰符: h / l */
        while (*fmt == 'l' || *fmt == 'h') fmt++;

        switch (*fmt)
        {
            case 'd':
            case 'i':
                emit_int(buf, size, &pos, va_arg(ap, int), width, pad);
                break;
            case 'u':
                emit_uint(buf, size, &pos, va_arg(ap, unsigned int), 10U, 0, width, pad);
                break;
            case 'x':
                emit_uint(buf, size, &pos, va_arg(ap, unsigned int), 16U, 0, width, pad);
                break;
            case 'X':
                emit_uint(buf, size, &pos, va_arg(ap, unsigned int), 16U, 1, width, pad);
                break;
            case 's':
                emit_str(buf, size, &pos, va_arg(ap, const char *));
                break;
            case 'c':
                emit_ch(buf, size, &pos, (char)va_arg(ap, int));
                break;
            case 'f':
                emit_float(buf, size, &pos, va_arg(ap, double), prec);
                break;
            default:
                if (*fmt) emit_ch(buf, size, &pos, *fmt);
                break;
        }
        if (*fmt) fmt++;
    }

    if (pos < size) buf[pos] = '\0';
    else buf[size - 1U] = '\0';
    return (int)pos;
}

int $Sub$$__0vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return sim_vsnprintf(buf, size, fmt, ap);
}

int $Sub$$__2snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = sim_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

int $Sub$$__0vsprintf(char *buf, const char *fmt, va_list ap)
{
    return sim_vsnprintf(buf, 1024U, fmt, ap);
}

int $Sub$$__2sprintf(char *buf, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = sim_vsnprintf(buf, 1024U, fmt, ap);
    va_end(ap);
    return r;
}

int $Sub$$vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return sim_vsnprintf(buf, size, fmt, ap);
}

int $Sub$$snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = sim_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

int $Sub$$vsprintf(char *buf, const char *fmt, va_list ap)
{
    return sim_vsnprintf(buf, 1024U, fmt, ap);
}

int $Sub$$sprintf(char *buf, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = sim_vsnprintf(buf, 1024U, fmt, ap);
    va_end(ap);
    return r;
}
