/**
 * @file    lora_transmission.h
 * @brief   LoRa 传输适配层接口（传感数据与控制指令收发）
 */
#ifndef SERVICES_LORA_TRANSMISSION_H
#define SERVICES_LORA_TRANSMISSION_H

#include "app_config.h"
#include "buzzer.h"
#include "delay.h"
#include "lora.h"
#include "oled.h"
#include "led.h"
#include "transmission_types.h"
#include "sensor_data.h"
#include "sensor_protocol.h"
#include "control_protocol.h"

uint8_t transmission_lora_init(void);
uint8_t transmission_lora_send(const sensor_data_t *data);
uint8_t transmission_lora_receive(sensor_data_t *out_data);
uint8_t transmission_lora_send_control(const control_cmd_t *cmd);
uint8_t transmission_lora_receive_control(control_cmd_t *out_cmd);
void transmission_lora_flush_rx(void);
uint8_t transmission_lora_is_ready(void);

#endif /* SERVICES_LORA_TRANSMISSION_H */
