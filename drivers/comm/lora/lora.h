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

uint8_t lora_init(uint32_t baudrate);
void lora_enter_config(void);
void lora_exit_config(void);
uint8_t lora_free(void);
uint8_t lora_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout);
uint8_t lora_at_test(void);

/* ==================== 参数配置接口 ==================== */

uint8_t lora_echo_config(lora_enable_t enable);
uint8_t lora_sw_reset(void);
uint8_t lora_flash_config(lora_enable_t enable);
uint8_t lora_default(void);
uint8_t lora_addr_config(uint16_t addr);
uint8_t lora_tpower_config(lora_tpower_t tpower);
uint8_t lora_workmode_config(lora_workmode_t workmode);
uint8_t lora_tmode_config(lora_tmode_t tmode);
uint8_t lora_wlrate_channel_config(lora_wlrate_t wlrate, uint8_t channel);
uint8_t lora_wltime_config(lora_wltime_t wltime);
uint8_t lora_uart_config(lora_uartrate_t baudrate, lora_uartpari_t parity);
uint8_t lora_apply_config(const lora_config_t *cfg);

#endif /* DRIVERS_LORA_H */
