/**
 * @file    lora_types.h
 * @brief   ATK-LORA-01 模块公共类型与错误码定义（无硬件依赖）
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

#define LORA_AT_CMD_MAX_LEN 32U /**< 单条 LoRa AT 指令最大缓冲长度（含结束符） */
#define LORA_CHANNEL_MAX    31U /**< 允许的最大信道号（0 ~ 31） */

/* ==================== 配置枚举 ==================== */

/**
 * @brief  使能开关枚举
 */
typedef enum {
    LORA_DISABLE = 0x00, /**< 关闭 */
    LORA_ENABLE  = 0x01  /**< 开启 */
} lora_enable_t;

/**
 * @brief  发射功率枚举
 */
typedef enum {
    LORA_TPOWER_11DBM = 0, /**< 11 dBm */
    LORA_TPOWER_14DBM = 1, /**< 14 dBm */
    LORA_TPOWER_17DBM = 2, /**< 17 dBm */
    LORA_TPOWER_20DBM = 3  /**< 20 dBm（默认） */
} lora_tpower_t;

/**
 * @brief  工作模式枚举
 */
typedef enum {
    LORA_WORKMODE_NORMAL   = 0, /**< 一般模式（默认） */
    LORA_WORKMODE_WAKEUP   = 1, /**< 唤醒模式 */
    LORA_WORKMODE_LOWPOWER = 2, /**< 省电模式 */
    LORA_WORKMODE_SIGNAL   = 3  /**< 信号强度模式 */
} lora_workmode_t;

/**
 * @brief  发射模式枚举
 */
typedef enum {
    LORA_TMODE_TT = 0, /**< 透明传输（默认） */
    LORA_TMODE_DT = 1  /**< 定向传输 */
} lora_tmode_t;

/**
 * @brief  空中速率枚举
 */
typedef enum {
    LORA_WLRATE_0K3  = 0, /**< 0.3 kbps */
    LORA_WLRATE_1K2  = 1, /**< 1.2 kbps */
    LORA_WLRATE_2K4  = 2, /**< 2.4 kbps */
    LORA_WLRATE_4K8  = 3, /**< 4.8 kbps */
    LORA_WLRATE_9K6  = 4, /**< 9.6 kbps */
    LORA_WLRATE_19K2 = 5  /**< 19.2 kbps（默认） */
} lora_wlrate_t;

/**
 * @brief  休眠时间枚举
 */
typedef enum {
    LORA_WLTIME_1S = 0, /**< 1 秒（默认） */
    LORA_WLTIME_2S = 1  /**< 2 秒 */
} lora_wltime_t;

/**
 * @brief  串口通信波特率枚举
 */
typedef enum {
    LORA_UARTRATE_1200BPS   = 0, /**< 1200 bps */
    LORA_UARTRATE_2400BPS   = 1, /**< 2400 bps */
    LORA_UARTRATE_4800BPS   = 2, /**< 4800 bps */
    LORA_UARTRATE_9600BPS   = 3, /**< 9600 bps */
    LORA_UARTRATE_19200BPS  = 4, /**< 19200 bps */
    LORA_UARTRATE_38400BPS  = 5, /**< 38400 bps */
    LORA_UARTRATE_57600BPS  = 6, /**< 57600 bps */
    LORA_UARTRATE_115200BPS = 7  /**< 115200 bps（默认） */
} lora_uartrate_t;

/**
 * @brief  串口通讯校验位枚举
 */
typedef enum {
    LORA_UARTPARI_NONE = 0, /**< 无校验（默认） */
    LORA_UARTPARI_EVEN = 1, /**< 偶校验 */
    LORA_UARTPARI_ODD  = 2  /**< 奇校验 */
} lora_uartpari_t;

/**
 * @brief  LoRa AT 响应分类结果
 */
typedef enum {
    LORA_RESP_IGNORE = 0, /**< 未匹配期望应答，继续等待 */
    LORA_RESP_MATCH  = 1, /**< 匹配期望应答 */
    LORA_RESP_ERROR  = 2  /**< 收到模块 ERROR 应答 */
} lora_resp_status_t;

/**
 * @brief  LoRa 模块聚合配置参数结构体
 */
typedef struct
{
    uint16_t addr;            /**< 设备地址 */
    lora_wlrate_t wlrate;     /**< 空中速率 */
    uint8_t channel;          /**< 信道（0 ~ 31） */
    lora_tpower_t tpower;     /**< 发射功率 */
    lora_workmode_t workmode; /**< 工作模式 */
    lora_tmode_t tmode;       /**< 发射模式 */
    lora_wltime_t wltime;     /**< 休眠时间 */
    lora_uartrate_t uartrate; /**< 串口波特率 */
    lora_uartpari_t uartpari; /**< 串口校验位 */
} lora_config_t;

#endif /* DRIVERS_LORA_TYPES_H */
