/**
 * @file    nbiot_transmission.h
 * @brief   NB-IoT 传输适配层接口（MQTT 上行发布、控制订阅、ACK 回执上报与断线自动重连）
 */
#ifndef SERVICES_NBIOT_TRANSMISSION_H
#define SERVICES_NBIOT_TRANSMISSION_H

#include "app_config.h"
#include "buzzer.h"
#include "delay.h"
#include "nbiot.h"
#include "oled.h"
#include "led.h"
#include "transmission_types.h"
#include "sensor_data.h"
#include "sensor_protocol.h"
#include "control_protocol.h"

#define CONTROL_MQTT_TOPIC     APP_NBIOT_TOPIC_CONTROL
#define CONTROL_ACK_MQTT_TOPIC APP_NBIOT_TOPIC_CONTROL_ACK

typedef struct
{
    uint8_t connected;
    int8_t csq;
} nbiot_status_t;

uint8_t transmission_nbiot_init(void);
uint8_t transmission_nbiot_maintain(void);
uint8_t transmission_nbiot_send(const sensor_data_t *data);
uint8_t transmission_nbiot_send_control_ack(const control_ack_t *ack);
uint8_t transmission_nbiot_receive_control(control_cmd_t *out_cmd);
nbiot_status_t transmission_nbiot_get_status(void);

#endif /* SERVICES_NBIOT_TRANSMISSION_H */
