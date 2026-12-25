/**
 * @file    nbiot.h
 * @brief   GA7 NB-IoT 模块硬件控制、AT 事务驱动与 MQTT 接收队列接口
 */
#ifndef DRIVERS_NBIOT_H
#define DRIVERS_NBIOT_H

#include <string.h>
#include <stdio.h>
#include "nbiot_types.h"
#include "nbiot_protocol.h"
#include "nbiot_usart.h"
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "sys.h"

/* AT响应等待超时时间（毫秒） */
#define NBIOT_AT_TIMEOUT   5000U  /* 普通命令超时 */
#define NBIOT_MQTT_TIMEOUT 15000U /* MQTT 打开/连接/订阅超时 */
#define NBIOT_LONG_TIMEOUT 50000U /* 长操作超时（网络注册等） */

/* ==================== 板级引脚映射（来源：board_gateway.h） ==================== */
#define NBIOT_PWR_GPIO_PORT           BOARD_NBIOT_PWR_GPIO_PORT
#define NBIOT_PWR_GPIO_PIN            BOARD_NBIOT_PWR_GPIO_PIN
#define NBIOT_PWR_GPIO_CLK_ENABLE()   BOARD_NBIOT_PWR_GPIO_CLK_ENABLE()

#define NBIOT_RESET_GPIO_PORT         BOARD_NBIOT_RESET_GPIO_PORT
#define NBIOT_RESET_GPIO_PIN          BOARD_NBIOT_RESET_GPIO_PIN
#define NBIOT_RESET_GPIO_CLK_ENABLE() BOARD_NBIOT_RESET_GPIO_CLK_ENABLE()

/* IO操作 */
#define NBIOT_PWR(x)                                                                                                                               \
    do {                                                                                                                                           \
        (x) ? GPIO_WriteBit(NBIOT_PWR_GPIO_PORT, NBIOT_PWR_GPIO_PIN, Bit_SET) : GPIO_WriteBit(NBIOT_PWR_GPIO_PORT, NBIOT_PWR_GPIO_PIN, Bit_RESET); \
    } while (0)

#define NBIOT_RESET(x)                                                                                                                                     \
    do {                                                                                                                                                   \
        (x) ? GPIO_WriteBit(NBIOT_RESET_GPIO_PORT, NBIOT_RESET_GPIO_PIN, Bit_SET) : GPIO_WriteBit(NBIOT_RESET_GPIO_PORT, NBIOT_RESET_GPIO_PIN, Bit_RESET); \
    } while (0)

/* ---------- 全局状态变量 ---------- */
extern volatile uint8_t g_nb_mqtt_connected; /* NB-IoT MQTT 连接状态 (1:已连接, 0:未连接) */

/* ---------- 初始化与基础操作 ---------- */
uint8_t nbiot_init(uint32_t baudrate);
uint8_t nbiot_at_test(void);
uint8_t nbiot_echo_config(nbiot_enable_t enable);
uint8_t nbiot_sw_reset(void);

/* ---------- 网络操作 ---------- */
uint8_t nbiot_check_sim(void);
uint8_t nbiot_get_csq(nbiot_csq_t *csq);
uint8_t nbiot_get_creg(nbiot_creg_stat_t *stat);
uint8_t nbiot_attach_network(void);
uint8_t nbiot_is_attached(void);
uint8_t nbiot_wait_attached(uint32_t timeout_ms);

/* ---------- MQTT 操作 ---------- */
uint8_t nbiot_mqtt_open(uint8_t socket_id, const char *host, uint16_t port);
uint8_t nbiot_mqtt_connect(uint8_t socket_id, const char *clientid,
                           const char *username, const char *password);
uint8_t nbiot_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                             const char *topic, uint8_t qos);
uint8_t nbiot_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                           uint8_t qos, uint8_t retain,
                           const char *topic, const char *payload);
uint8_t nbiot_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                               uint8_t qos, uint8_t retain,
                               const char *topic, const char *payload_hex);
uint8_t nbiot_mqtt_close(uint8_t socket_id);

/* ---------- 消息接收（轮询） ---------- */
uint8_t nbiot_mqtt_recv(nbiot_mqtt_recv_t *recv);

/* ---------- 工具函数（兼容保留，转发至 nbiot_protocol） ---------- */
int escape_json_for_at(char *dst, size_t dst_len, const char *src);

/* ---------- 时间获取 ---------- */
uint8_t nbiot_get_timestamp(uint32_t *timestamp);

#endif /* DRIVERS_NBIOT_H */
