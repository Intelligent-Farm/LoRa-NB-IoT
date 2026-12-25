/**
 * @file    lora_protocol.h
 * @brief   ATK-LORA-01 AT 指令序列化与响应/透传帧反序列化接口（纯协议层，无硬件依赖）
 */
#ifndef DRIVERS_LORA_PROTOCOL_H
#define DRIVERS_LORA_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>
#include "lora_types.h"

/* ==================== AT 指令序列化（编码） ==================== */

/**
 * @brief   构建 AT 测试指令（"AT"）
 * @param   buf  - 输出缓冲区
 * @param   size - 缓冲区大小（字节，含结尾 '\0'）
 * @retval  >= 0 : 写入的指令长度（不含 '\0'）
 *          < 0  : 参数非法或缓冲区不足
 */
int lora_proto_build_at_test(char *buf, size_t size);

/**
 * @brief   构建指令回显配置命令（"ATE0" / "ATE1"）
 * @param   enable - 使能枚举
 * @param   buf    - 输出缓冲区
 * @param   size   - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_echo(lora_enable_t enable, char *buf, size_t size);

/**
 * @brief   构建软件复位命令（"AT+RESET"）
 * @param   buf  - 输出缓冲区
 * @param   size - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_sw_reset(char *buf, size_t size);

/**
 * @brief   构建参数保存配置命令（"AT+FLASH=0/1"）
 * @param   enable - 使能枚举
 * @param   buf    - 输出缓冲区
 * @param   size   - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_flash(lora_enable_t enable, char *buf, size_t size);

/**
 * @brief   构建恢复出厂设置命令（"AT+DEFAULT"）
 * @param   buf  - 输出缓冲区
 * @param   size - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_default(char *buf, size_t size);

/**
 * @brief   构建设备地址配置命令（"AT+ADDR=XX,XX"）
 * @param   addr - 16 位设备地址
 * @param   buf  - 输出缓冲区
 * @param   size - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_addr(uint16_t addr, char *buf, size_t size);

/**
 * @brief   构建发射功率配置命令（"AT+TPOWER=n"）
 * @param   tpower - 发射功率枚举
 * @param   buf    - 输出缓冲区
 * @param   size   - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_tpower(lora_tpower_t tpower, char *buf, size_t size);

/**
 * @brief   构建工作模式配置命令（"AT+CWMODE=n"）
 * @param   workmode - 工作模式枚举
 * @param   buf      - 输出缓冲区
 * @param   size     - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_workmode(lora_workmode_t workmode, char *buf, size_t size);

/**
 * @brief   构建发送模式配置命令（"AT+TMODE=n"）
 * @param   tmode - 发送模式枚举
 * @param   buf   - 输出缓冲区
 * @param   size  - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_tmode(lora_tmode_t tmode, char *buf, size_t size);

/**
 * @brief   构建空中速率和信道配置命令（"AT+WLRATE=ch,rate"）
 * @param   wlrate  - 空中速率枚举（LORA_WLRATE_1K2 ~ LORA_WLRATE_19K2）
 * @param   channel - 信道（0 ~ LORA_CHANNEL_MAX）
 * @param   buf     - 输出缓冲区
 * @param   size    - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_wlrate_channel(lora_wlrate_t wlrate, uint8_t channel, char *buf, size_t size);

/**
 * @brief   构建休眠时间配置命令（"AT+WLTIME=n"）
 * @param   wltime - 休眠时间枚举
 * @param   buf    - 输出缓冲区
 * @param   size   - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_wltime(lora_wltime_t wltime, char *buf, size_t size);

/**
 * @brief   构建串口参数配置命令（"AT+UART=rate,parity"）
 * @param   baudrate - 串口波特率枚举
 * @param   parity   - 串口校验位枚举
 * @param   buf      - 输出缓冲区
 * @param   size     - 缓冲区大小
 * @retval  >= 0 : 写入长度；< 0 : 参数非法或缓冲区不足
 */
int lora_proto_build_uart(lora_uartrate_t baudrate, lora_uartpari_t parity, char *buf, size_t size);

/**
 * @brief   一次性校验聚合配置结构体中全部字段的合法性
 * @param   cfg - 待校验的配置结构体指针
 * @retval  1 - 全部参数合法；0 - 指针为空或存在非法字段
 */
int lora_proto_validate_config(const lora_config_t *cfg);

/* ==================== AT 响应与透传帧反序列化（解码） ==================== */

/**
 * @brief   解析 LoRa AT 响应帧
 * @param   frame        - 模块返回帧字符串
 * @param   expected_ack - 期望匹配的子串（如 "OK"）
 * @retval  LORA_RESP_MATCH  - 包含期望应答
 *          LORA_RESP_ERROR  - 包含 "ERROR"
 *          LORA_RESP_IGNORE - 其它内容或空参数
 */
lora_resp_status_t lora_proto_parse_ack(const char *frame, const char *expected_ack);

/**
 * @brief   裁剪串口透传帧首尾空白并提取 JSON 对象切片
 * @param   raw       - 原始接收字节缓冲区
 * @param   raw_len   - 原始字节长度
 * @param   out_start - 输出：裁剪后的 JSON 起始指针
 * @param   out_len   - 输出：裁剪后的有效长度
 * @retval  1 - 提取到以 '{' 开头的非空候选 JSON 帧
 *          0 - 空帧、纯空白或非 '{' 开头的杂波帧
 */
int lora_proto_extract_json_frame(const uint8_t *raw, size_t raw_len,
                                  const char **out_start, size_t *out_len);

#endif /* DRIVERS_LORA_PROTOCOL_H */
