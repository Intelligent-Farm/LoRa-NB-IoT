/**
 * @file    lora_types.h
 * @brief   亿佰特 E22-T 系列 LoRa 模块公共类型与错误码定义（无硬件依赖）
 */
#ifndef DRIVERS_LORA_TYPES_H
#define DRIVERS_LORA_TYPES_H

#include <stdint.h>

/* ==================== 通用错误码 ==================== */

#define LORA_EOK      0U /**< 没有错误 */
#define LORA_ERROR    1U /**< 通用错误 */
#define LORA_ETIMEOUT 2U /**< 超时错误 */
#define LORA_EINVAL   3U /**< 参数错误 */
#define LORA_EBUSY    4U /**< 忙错误 */

/* ==================== 发送错误码 ==================== */

#define LORA_PRINTF_OK            0U /**< 发送成功 */
#define LORA_PRINTF_ERR_FORMAT    1U /**< 格式化错误（参数非法） */
#define LORA_PRINTF_ERR_TRUNCATED 2U /**< 输出被截断（缓冲区不足，仍发送截断内容） */

/* ==================== 协议常量 ==================== */

#define LORA_AT_CMD_MAX_LEN   32U     /**< 单条 LoRa AT 指令最大缓冲长度（含结束符） */
#define LORA_CONFIG_BAUDRATE  9600U   /**< E22-T 配置模式（模式 2）固定串口波特率 */
#define LORA_CHANNEL_MAX      83U     /**< E22-400 频段最大信道号（0 ~ 83，410.125 + CH MHz） */
#define LORA_BROADCAST_ADDR   0xFFFFU /**< E22-T 广播/监听地址 */
#define LORA_DIRECTED_HDR_LEN 3U      /**< 定点传输帧头字节数（ADDH + ADDL + CH） */

/* ==================== 配置枚举（严格对齐 E22-T 手册第 7 章） ==================== */

/**
 * @brief  使能开关枚举
 */
typedef enum {
    LORA_DISABLE = 0x00, /**< 关闭 */
    LORA_ENABLE  = 0x01  /**< 开启 */
} lora_enable_t;

/**
 * @brief  发射功率档位枚举（E22-T：0 为最大功率；T22 为 22/17/14/10 dBm，T30 为 30/27/24/21 dBm）
 */
typedef enum {
    LORA_TPOWER_MAX  = 0, /**< 最大功率（T22：22 dBm / T30：30 dBm，默认） */
    LORA_TPOWER_HIGH = 1, /**< 高功率（T22：17 dBm / T30：27 dBm） */
    LORA_TPOWER_MID  = 2, /**< 中功率（T22：14 dBm / T30：24 dBm） */
    LORA_TPOWER_LOW  = 3  /**< 低功率（T22：10 dBm / T30：21 dBm） */
} lora_tpower_t;

/**
 * @brief  无线发送方式枚举（AT+TRANS）
 */
typedef enum {
    LORA_TMODE_TT = 0, /**< 透明传输（默认） */
    LORA_TMODE_DT = 1  /**< 定点传输（前 3 字节为目标地址高/低与目标信道） */
} lora_tmode_t;

/**
 * @brief  无线空中速率枚举（E22-400/900 频段，AT+RATE）
 */
typedef enum {
    LORA_WLRATE_2K4  = 2, /**< 2.4 kbps（默认） */
    LORA_WLRATE_4K8  = 3, /**< 4.8 kbps */
    LORA_WLRATE_9K6  = 4, /**< 9.6 kbps */
    LORA_WLRATE_19K2 = 5, /**< 19.2 kbps */
    LORA_WLRATE_38K4 = 6, /**< 38.4 kbps */
    LORA_WLRATE_62K5 = 7  /**< 62.5 kbps */
} lora_wlrate_t;

/**
 * @brief  串口分包长度枚举（AT+PACKET）
 */
typedef enum {
    LORA_PACKET_240B = 0, /**< 240 字节（默认） */
    LORA_PACKET_128B = 1, /**< 128 字节 */
    LORA_PACKET_64B  = 2, /**< 64 字节 */
    LORA_PACKET_32B  = 3  /**< 32 字节 */
} lora_packet_t;

/**
 * @brief  传输模式串口波特率枚举（AT+UART 第 1 参数）
 */
typedef enum {
    LORA_UARTRATE_1200BPS   = 0, /**< 1200 bps */
    LORA_UARTRATE_2400BPS   = 1, /**< 2400 bps */
    LORA_UARTRATE_4800BPS   = 2, /**< 4800 bps */
    LORA_UARTRATE_9600BPS   = 3, /**< 9600 bps（默认） */
    LORA_UARTRATE_19200BPS  = 4, /**< 19200 bps */
    LORA_UARTRATE_38400BPS  = 5, /**< 38400 bps */
    LORA_UARTRATE_57600BPS  = 6, /**< 57600 bps */
    LORA_UARTRATE_115200BPS = 7  /**< 115200 bps */
} lora_uartrate_t;

/**
 * @brief  传输模式串口校验位枚举（E22-T AT+UART 第 2 参数：0 无、1 奇、2 偶）
 */
typedef enum {
    LORA_UARTPARI_NONE = 0, /**< 无校验 8N1（默认） */
    LORA_UARTPARI_ODD  = 1, /**< 奇校验 8O1 */
    LORA_UARTPARI_EVEN = 2  /**< 偶校验 8E1 */
} lora_uartpari_t;

/**
 * @brief  LoRa AT 响应分类结果
 */
typedef enum {
    LORA_RESP_IGNORE = 0, /**< 未匹配期望应答，继续等待 */
    LORA_RESP_MATCH  = 1, /**< 匹配期望应答 */
    LORA_RESP_ERROR  = 2  /**< 收到模块错误应答（=ERR / ERROR） */
} lora_resp_status_t;

/**
 * @brief  E22-T LoRa 模块聚合配置参数结构体
 */
typedef struct
{
    uint16_t addr;            /**< 16 位模块通信地址（0 ~ 65535） */
    uint8_t netid;            /**< 8 位网络码（0 ~ 255，同网互通需一致） */
    uint8_t channel;          /**< 通信信道（0 ~ LORA_CHANNEL_MAX） */
    lora_wlrate_t wlrate;     /**< 无线空中速率 */
    lora_tpower_t tpower;     /**< 发射功率档位 */
    lora_tmode_t tmode;       /**< 传输方式（透明 / 定点） */
    lora_packet_t packet_len; /**< 串口分包长度 */
    lora_enable_t lbt;        /**< LBT 先听后发避让开关 */
    lora_enable_t drssi;      /**< 接收数据包尾随 RSSI 字节开关 */
    lora_enable_t router;     /**< 中继转发功能开关 */
    lora_uartrate_t uartrate; /**< 传输模式串口波特率 */
    lora_uartpari_t uartpari; /**< 传输模式串口校验位 */
} lora_config_t;

#endif /* DRIVERS_LORA_TYPES_H */
