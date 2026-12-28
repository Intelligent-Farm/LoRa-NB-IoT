/**
 * @file    lora.h
 * @brief   亿佰特 E22-T 系列 LoRa 模块硬件控制、AT 配置与定点发送驱动接口
 */
#ifndef DRIVERS_LORA_H
#define DRIVERS_LORA_H

#include <string.h>
#include <stdio.h>
#include "lora_types.h"
#include "lora_protocol.h"
#include "lora_usart.h"
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "sys.h"

/* AT 响应等待超时时间（毫秒） */
#define LORA_AT_TIMEOUT 300U

/* 板级引脚映射（来源：board_*.h；E22-T 硬件接线：M0=GND，M1=BOARD_LORA_MD0_*，AUX=BOARD_LORA_AUX_*） */
#define LORA_AUX_GPIO_PORT         BOARD_LORA_AUX_GPIO_PORT
#define LORA_AUX_GPIO_PIN          BOARD_LORA_AUX_GPIO_PIN
#define LORA_AUX_GPIO_CLK_ENABLE() BOARD_LORA_AUX_GPIO_CLK_ENABLE()

#define LORA_M1_GPIO_PORT          BOARD_LORA_MD0_GPIO_PORT
#define LORA_M1_GPIO_PIN           BOARD_LORA_MD0_GPIO_PIN
#define LORA_M1_GPIO_CLK_ENABLE()  BOARD_LORA_MD0_GPIO_CLK_ENABLE()

/* IO 操作（E22-T：AUX 高电平空闲/低电平忙；M0 固定接地，M1=0 为模式 0 传输，M1=1 为模式 2 配置） */
#define LORA_AUX() GPIO_ReadInputDataBit(LORA_AUX_GPIO_PORT, LORA_AUX_GPIO_PIN)
#define LORA_M1(x)                                                                                                                           \
    do {                                                                                                                                     \
        (x) ? GPIO_WriteBit(LORA_M1_GPIO_PORT, LORA_M1_GPIO_PIN, Bit_SET) : GPIO_WriteBit(LORA_M1_GPIO_PORT, LORA_M1_GPIO_PIN, Bit_RESET);   \
    } while (0)

/* ==================== 基础控制接口 ==================== */

/**
 * @brief  初始化 E22-T LoRa 硬件引脚与串口，并进入配置模式（9600 8N1）执行型号查询握手
 * @param[in] baudrate 传输模式（模式 0）下使用的 UART 通信波特率（如 115200）
 * @retval LORA_EOK   初始化与握手成功
 * @retval LORA_ERROR 模块无响应或握手失败
 */
uint8_t lora_init(uint32_t baudrate);

/**
 * @brief  拉高 M1 引脚（M1=1, M0=0）进入模式 2 配置模式，并自动将串口切换为 9600 8N1
 */
void lora_enter_config(void);

/**
 * @brief  拉低 M1 引脚（M1=0, M0=0）退回模式 0 传输模式，并自动将串口切回运行波特率
 */
void lora_exit_config(void);

/**
 * @brief  检测 E22-T 模块 AUX 引脚以判断当前是否空闲（高电平表示空闲，低电平表示忙）
 * @retval LORA_EOK   模块空闲（AUX=1）
 * @retval LORA_EBUSY 模块忙（AUX=0）
 */
uint8_t lora_free(void);

/**
 * @brief  向 E22-T 模块发送 AT 指令并带超时等待期望应答（不追加回车换行以兼容全固件版本）
 * @param[in] cmd     待发送 AT 指令字符串
 * @param[in] ack     期望匹配的响应子串（支持 `'|'` 分隔多选一；传入 NULL 表示不等待应答）
 * @param[in] timeout 等待超时时间（单位：毫秒；0 表示不等待）
 * @retval LORA_EOK      匹配到期望应答（或无需等待）
 * @retval LORA_EINVAL   命令为空或 ack 为空字符串
 * @retval LORA_ERROR    收到模块错误应答（`=ERR`）
 * @retval LORA_ETIMEOUT 等待应答超时
 */
uint8_t lora_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout);

/**
 * @brief  执行 E22-T 型号查询连通性握手（`"AT+DEVTYPE=?"`，最多重试 5 次）
 * @retval LORA_EOK   握手通过
 * @retval LORA_ERROR 重试耗尽仍无有效响应
 */
uint8_t lora_at_test(void);

/**
 * @brief  定点传输模式下一次性连续发送 3 字节目标帧头（ADDH/ADDL/CH）与载荷数据
 * @param[in] dst_addr    目标 16 位模块地址
 * @param[in] dst_channel 目标通信信道（0 ~ LORA_CHANNEL_MAX）
 * @param[in] payload     待发送载荷字节指针
 * @param[in] payload_len 载荷字节长度
 * @retval LORA_PRINTF_OK            发送成功
 * @retval LORA_PRINTF_ERR_FORMAT    参数非法或信道超限
 * @retval LORA_PRINTF_ERR_TRUNCATED 超过发送缓冲上限（已发送截断内容）
 */
uint8_t lora_send_directed(uint16_t dst_addr, uint8_t dst_channel,
                           const uint8_t *payload, uint16_t payload_len);

/* ==================== 参数配置接口 ==================== */

/**
 * @brief  触发 E22-T 软件复位并等待复位完成（约 40 ms）
 * @retval LORA_EOK   复位成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_sw_reset(void);

/**
 * @brief  将 E22-T 恢复出厂默认配置并等待重启完成
 * @retval LORA_EOK   恢复成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_default(void);

/**
 * @brief  配置 E22-T 16 位模块通信地址（AT+ADDR）
 * @param[in] addr 16 位模块地址
 * @retval LORA_EOK   配置成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_addr_config(uint16_t addr);

/**
 * @brief  配置 E22-T 8 位网络码（AT+NETID）
 * @param[in] netid 8 位网络码（0 ~ 255）
 * @retval LORA_EOK   配置成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_netid_config(uint8_t netid);

/**
 * @brief  配置 E22-T 通信信道（AT+CHANNEL）
 * @param[in] channel 通信信道号（0 ~ LORA_CHANNEL_MAX）
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_channel_config(uint8_t channel);

/**
 * @brief  配置 E22-T 无线空中速率（AT+RATE）
 * @param[in] wlrate 空中速率枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_rate_config(lora_wlrate_t wlrate);

/**
 * @brief  配置 E22-T 发射功率档位（AT+POWER）
 * @param[in] tpower 发射功率枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_tpower_config(lora_tpower_t tpower);

/**
 * @brief  配置 E22-T 无线发送方式（透明 / 定点，AT+TRANS）
 * @param[in] tmode 发送方式枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_tmode_config(lora_tmode_t tmode);

/**
 * @brief  配置 E22-T 串口打包长度（AT+PACKET）
 * @param[in] packet_len 分包长度枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_packet_config(lora_packet_t packet_len);

/**
 * @brief  配置 E22-T LBT 先听后发避让开关（AT+LBT）
 * @param[in] enable 使能开关枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_lbt_config(lora_enable_t enable);

/**
 * @brief  配置 E22-T 接收数据尾随 RSSI 开关（AT+DRSSI）
 * @param[in] enable 使能开关枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_drssi_config(lora_enable_t enable);

/**
 * @brief  配置 E22-T 中继转发开关（AT+ROUTER）
 * @param[in] enable 使能开关枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_router_config(lora_enable_t enable);

/**
 * @brief  配置 E22-T 传输模式串口波特率与校验位（AT+UART）
 * @param[in] baudrate 串口波特率枚举
 * @param[in] parity   串口校验位枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_uart_config(lora_uartrate_t baudrate, lora_uartpari_t parity);

/**
 * @brief  在配置模式下一次性校验并批量下发完整 E22-T 参数配置，退回传输模式后自动生效
 * @param[in] cfg 参数配置结构体指针
 * @retval LORA_EOK    全部参数配置成功
 * @retval LORA_EINVAL 配置指针为空或存在非法字段
 * @retval LORA_ERROR  某项配置下发失败
 */
uint8_t lora_apply_config(const lora_config_t *cfg);

#endif /* DRIVERS_LORA_H */
