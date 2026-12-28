/**
 * @file    lora_protocol.h
 * @brief   亿佰特 E22-T AT 指令序列化、定点帧头编码与响应/数据帧解析接口（纯协议层，无硬件依赖）
 */
#ifndef DRIVERS_LORA_PROTOCOL_H
#define DRIVERS_LORA_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>
#include "lora_types.h"

/* ==================== AT 指令序列化（编码，无尾随回车换行以兼容全版本固件） ==================== */

/**
 * @brief  构建产品型号查询指令（`"AT+DEVTYPE=?"`，用作连通性握手）
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（字节，含末尾 `\0`）
 * @return 写入的指令长度（不含 `\0`，`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_devtype_query(char *buf, size_t size);

/**
 * @brief  构建软件版本查询指令（`"AT+FWCODE=?"`）
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_fwcode_query(char *buf, size_t size);

/**
 * @brief  构建软件复位指令（`"AT+RESET"`）
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_sw_reset(char *buf, size_t size);

/**
 * @brief  构建恢复出厂设置指令（`"AT+DEFAULT"`）
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_default(char *buf, size_t size);

/**
 * @brief  构建通信地址配置指令（`"AT+ADDR=<0..65535>"`）
 * @param[in]  addr 16 位模块通信地址
 * @param[out] buf  输出缓冲区
 * @param[in]  size 缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_addr(uint16_t addr, char *buf, size_t size);

/**
 * @brief  构建通信网络码配置指令（`"AT+NETID=<0..255>"`）
 * @param[in]  netid 8 位网络码
 * @param[out] buf   输出缓冲区
 * @param[in]  size  缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_netid(uint8_t netid, char *buf, size_t size);

/**
 * @brief  构建通信信道配置指令（`"AT+CHANNEL=<0..83>"`）
 * @param[in]  channel 通信信道号（0 ~ LORA_CHANNEL_MAX）
 * @param[out] buf     输出缓冲区
 * @param[in]  size    缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_channel(uint8_t channel, char *buf, size_t size);

/**
 * @brief  构建无线空中速率配置指令（`"AT+RATE=<2..7>"`）
 * @param[in]  wlrate 空中速率枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_rate(lora_wlrate_t wlrate, char *buf, size_t size);

/**
 * @brief  构建发射功率档位配置指令（`"AT+POWER=<0..3>"`）
 * @param[in]  tpower 发射功率枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_power(lora_tpower_t tpower, char *buf, size_t size);

/**
 * @brief  构建无线发送方式配置指令（`"AT+TRANS=<0|1>"`）
 * @param[in]  tmode 发送方式枚举（透明 / 定点）
 * @param[out] buf   输出缓冲区
 * @param[in]  size  缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_trans(lora_tmode_t tmode, char *buf, size_t size);

/**
 * @brief  构建串口打包长度配置指令（`"AT+PACKET=<0..3>"`）
 * @param[in]  packet_len 分包长度枚举
 * @param[out] buf        输出缓冲区
 * @param[in]  size       缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_packet(lora_packet_t packet_len, char *buf, size_t size);

/**
 * @brief  构建 LBT 先听后发避让开关配置指令（`"AT+LBT=<0|1>"`）
 * @param[in]  enable 使能开关枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_lbt(lora_enable_t enable, char *buf, size_t size);

/**
 * @brief  构建接收数据包尾随 RSSI 开关配置指令（`"AT+DRSSI=<0|1>"`）
 * @param[in]  enable 使能开关枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_drssi(lora_enable_t enable, char *buf, size_t size);

/**
 * @brief  构建中继转发开关配置指令（`"AT+ROUTER=<0|1>"`）
 * @param[in]  enable 使能开关枚举
 * @param[out] buf    输出缓冲区
 * @param[in]  size   缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_router(lora_enable_t enable, char *buf, size_t size);

/**
 * @brief  构建传输模式串口参数配置指令（`"AT+UART=<baud>,<parity>"`）
 * @param[in]  baudrate 串口波特率枚举
 * @param[in]  parity   串口校验位枚举
 * @param[out] buf      输出缓冲区
 * @param[in]  size     缓冲区总容量（字节）
 * @return 写入的指令长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int lora_proto_build_uart(lora_uartrate_t baudrate, lora_uartpari_t parity, char *buf, size_t size);

/**
 * @brief  构建定点传输 3 字节二进制目标帧头（`[ADDH, ADDL, CH]`）
 * @param[in]  dst_addr    目标 16 位模块地址
 * @param[in]  dst_channel 目标通信信道（0 ~ LORA_CHANNEL_MAX）
 * @param[out] out_hdr     3 字节帧头输出数组
 * @retval 1 构建成功
 * @retval 0 输出指针为空或信道超限
 */
int lora_proto_build_directed_header(uint16_t dst_addr, uint8_t dst_channel,
                                     uint8_t out_hdr[LORA_DIRECTED_HDR_LEN]);

/**
 * @brief  将串口波特率枚举换算为实际波特率数值（bps）
 * @param[in] baudrate 串口波特率枚举
 * @return 对应波特率数值（如 115200）；枚举非法时返回 0
 */
uint32_t lora_proto_uartrate_to_bps(lora_uartrate_t baudrate);

/**
 * @brief  一次性校验聚合配置结构体中全部字段的合法性
 * @param[in] cfg 待校验的 LoRa 配置结构体指针
 * @retval 1 全部参数合法
 * @retval 0 指针为空或存在非法字段
 */
int lora_proto_validate_config(const lora_config_t *cfg);

/* ==================== AT 响应与数据帧反序列化（解码） ==================== */

/**
 * @brief  解析 E22-T AT 响应帧（支持用 `'|'` 分隔多个候选成功应答子串，如 `"=OK|AT+POWER="`）
 * @param[in] frame        模块返回帧字符串
 * @param[in] expected_ack 期望匹配的应答子串（可用 `'|'` 指定多选一匹配）
 * @retval LORA_RESP_MATCH  匹配到期望应答子串
 * @retval LORA_RESP_ERROR  收到模块错误应答（`"=ERR"` 或独立 `"ERROR"` 行）
 * @retval LORA_RESP_IGNORE 其它内容或空参数
 */
lora_resp_status_t lora_proto_parse_ack(const char *frame, const char *expected_ack);

/**
 * @brief  裁剪串口接收帧首尾空白并提取候选 JSON 对象切片
 * @param[in]  raw       原始接收字节缓冲区
 * @param[in]  raw_len   原始字节长度
 * @param[out] out_start 裁剪后的 JSON 起始指针输出
 * @param[out] out_len   裁剪后的有效字节数输出
 * @retval 1 提取到以 `'{'` 开头的非空候选 JSON 帧
 * @retval 0 空帧、纯空白、空指针或非 `'{'` 开头的杂波帧
 */
int lora_proto_extract_json_frame(const uint8_t *raw, size_t raw_len,
                                  const char **out_start, size_t *out_len);

#endif /* DRIVERS_LORA_PROTOCOL_H */
