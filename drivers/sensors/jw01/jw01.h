/**
 * @file    jw01.h
 * @brief   JW01 二氧化碳传感器驱动接口
 */
#ifndef DRIVERS_JW01_H
#define DRIVERS_JW01_H

#include "jw01_usart.h"
#include <string.h>
#include <stdio.h>

/* JW01 传感器数据包长度与运行期缓存过期超时 (ms) */
#define JW01_PACKET_LEN      6
#define JW01_DATA_TIMEOUT_MS 3000U

/**
 * @brief  JW01 传感器状态枚举
 */
typedef enum {
    JW01_OK = 0,       /**< 操作成功 */
    JW01_ERR_CHECKSUM, /**< 帧校验和错误 */
    JW01_ERR_TIMEOUT,  /**< 接收或数据过期超时 */
    JW01_ERR_INVALID   /**< 参数非法 */
} jw01_status_t;

/**
 * @brief  初始化 JW01 传感器串口并阻塞等待首帧有效数据完成握手自检
 * @retval JW01_EOK         初始化及首帧握手成功
 * @retval JW01_ERR_TIMEOUT 最长等待 5 秒仍未收到有效帧
 */
uint8_t jw01_init(void);

/**
 * @brief  非阻塞读取后台中断缓存的最新二氧化碳浓度
 * @param[out] ppm CO2 浓度输出指针（单位：ppm）
 * @retval JW01_EOK         读取成功
 * @retval JW01_ERR_INVALID 输出指针为空
 * @retval JW01_ERR_TIMEOUT 尚未收到有效帧或超过 JW01_DATA_TIMEOUT_MS 未更新
 */
uint8_t jw01_measure(uint16_t *ppm);

/* 底层帧接收标志（是否需要暴露可根据需求） */
// uint8_t jw01_get_rx_flag(void);

#endif
