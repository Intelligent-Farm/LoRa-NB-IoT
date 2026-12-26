/**
 * @file    lora.h
 * @brief   ATK-LORA-01 模块硬件控制与 AT 驱动接口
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

/* AT响应等待超时时间（毫秒） */
#define LORA_AT_TIMEOUT 500U

/* 板级引脚映射（来源：board_*.h） */
#define LORA_AUX_GPIO_PORT         BOARD_LORA_AUX_GPIO_PORT
#define LORA_AUX_GPIO_PIN          BOARD_LORA_AUX_GPIO_PIN
#define LORA_AUX_GPIO_CLK_ENABLE() BOARD_LORA_AUX_GPIO_CLK_ENABLE()

#define LORA_MD0_GPIO_PORT         BOARD_LORA_MD0_GPIO_PORT
#define LORA_MD0_GPIO_PIN          BOARD_LORA_MD0_GPIO_PIN
#define LORA_MD0_GPIO_CLK_ENABLE() BOARD_LORA_MD0_GPIO_CLK_ENABLE()

/* IO操作 */
#define LORA_AUX() GPIO_ReadInputDataBit(LORA_AUX_GPIO_PORT, LORA_AUX_GPIO_PIN)
#define LORA_MD0(x)                                                                                                                            \
    do {                                                                                                                                       \
        (x) ? GPIO_WriteBit(LORA_MD0_GPIO_PORT, LORA_MD0_GPIO_PIN, Bit_SET) : GPIO_WriteBit(LORA_MD0_GPIO_PORT, LORA_MD0_GPIO_PIN, Bit_RESET); \
    } while (0)

/* ==================== 基础控制接口 ==================== */

/**
 * @brief  初始化 LoRa 硬件引脚与串口，并进入配置模式执行 AT 连通性握手
 * @param[in] baudrate LoRa 模块 UART 通信波特率
 * @retval LORA_EOK   初始化与握手成功
 * @retval LORA_ERROR 模块无响应或握手失败
 */
uint8_t lora_init(uint32_t baudrate);

/**
 * @brief  拉高 MD0 引脚使 LoRa 模块进入 AT 参数配置模式
 */
void lora_enter_config(void);

/**
 * @brief  拉低 MD0 引脚使 LoRa 模块退出配置模式并恢复正常通信模式
 */
void lora_exit_config(void);

/**
 * @brief  检测 LoRa 模块 AUX 引脚以判断当前是否空闲（低电平表示空闲）
 * @retval LORA_EOK   模块空闲
 * @retval LORA_EBUSY 模块忙
 */
uint8_t lora_free(void);

/**
 * @brief  向 LoRa 模块发送 AT 指令并带超时等待期望应答
 * @param[in] cmd     待发送 AT 指令字符串（内部自动追加 `\r\n`）
 * @param[in] ack     期望匹配的响应子串（传入 NULL 表示不等待应答）
 * @param[in] timeout 等待超时时间（单位：毫秒；0 表示不等待）
 * @retval LORA_EOK      匹配到期望应答（或无需等待）
 * @retval LORA_EINVAL   命令为空或 ack 为空字符串
 * @retval LORA_ERROR    收到模块错误应答
 * @retval LORA_ETIMEOUT 等待应答超时
 */
uint8_t lora_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout);

/**
 * @brief  执行 LoRa 模块 AT 指令连通性测试（最多重试 10 次）
 * @retval LORA_EOK   测试通过
 * @retval LORA_ERROR 重试耗尽仍无正常响应
 */
uint8_t lora_at_test(void);

/* ==================== 参数配置接口 ==================== */

/**
 * @brief  配置 LoRa 模块指令回显开关
 * @param[in] enable 回显使能枚举（LORA_DISABLE / LORA_ENABLE）
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_echo_config(lora_enable_t enable);

/**
 * @brief  触发 LoRa 模块软件复位
 * @retval LORA_EOK   复位命令执行成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_sw_reset(void);

/**
 * @brief  配置 LoRa 模块参数掉电保存（Flash）开关
 * @param[in] enable 保存使能枚举（LORA_DISABLE / LORA_ENABLE）
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_flash_config(lora_enable_t enable);

/**
 * @brief  将 LoRa 模块恢复出厂默认配置
 * @retval LORA_EOK   恢复成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_default(void);

/**
 * @brief  配置 LoRa 模块 16 位设备地址
 * @param[in] addr 16 位设备地址
 * @retval LORA_EOK   配置成功
 * @retval LORA_ERROR 模块应答失败或超时
 */
uint8_t lora_addr_config(uint16_t addr);

/**
 * @brief  配置 LoRa 模块发射功率
 * @param[in] tpower 发射功率枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_tpower_config(lora_tpower_t tpower);

/**
 * @brief  配置 LoRa 模块工作模式
 * @param[in] workmode 工作模式枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_workmode_config(lora_workmode_t workmode);

/**
 * @brief  配置 LoRa 模块发射模式（透明/定向）
 * @param[in] tmode 发射模式枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_tmode_config(lora_tmode_t tmode);

/**
 * @brief  配置 LoRa 模块空中速率与通信信道
 * @param[in] wlrate  空中速率枚举
 * @param[in] channel 通信信道号（0 ~ LORA_CHANNEL_MAX）
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_wlrate_channel_config(lora_wlrate_t wlrate, uint8_t channel);

/**
 * @brief  配置 LoRa 模块休眠唤醒周期
 * @param[in] wltime 休眠时间枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_wltime_config(lora_wltime_t wltime);

/**
 * @brief  配置 LoRa 模块串口波特率与校验位
 * @param[in] baudrate 串口波特率枚举
 * @param[in] parity   串口校验位枚举
 * @retval LORA_EOK    配置成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  模块应答失败或超时
 */
uint8_t lora_uart_config(lora_uartrate_t baudrate, lora_uartpari_t parity);

/**
 * @brief  在配置模式下一次性校验并批量下发完整 LoRa 参数配置
 * @param[in] cfg 参数配置结构体指针
 * @retval LORA_EOK    全部参数配置成功
 * @retval LORA_EINVAL 配置指针为空或存在非法字段
 * @retval LORA_ERROR  某项配置下发失败
 */
uint8_t lora_apply_config(const lora_config_t *cfg);

#endif /* DRIVERS_LORA_H */
