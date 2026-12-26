/**
 * @file    sht30.h
 * @brief   SHT30温湿度传感器驱动头文件
 * @author  Lora项目组
 * @date    2024-01-15
 * @version 1.0.0
 */

#ifndef DRIVERS_SHT30_H
#define DRIVERS_SHT30_H

#include "sht30_i2c.h"
#include "delay.h"

/* ==================== SHT30 命令定义 ==================== */

#define SHT30_CMD_MEAS_HIGH_REP  0x2C06 /* 高重复性测量（推荐） */
#define SHT30_CMD_MEAS_MED_REP   0x2C0D /* 中重复性测量 */
#define SHT30_CMD_MEAS_LOW_REP   0x2C10 /* 低重复性测量 */
#define SHT30_CMD_SOFT_RESET     0x30A2 /* 软复位 */
#define SHT30_CMD_HEATER_ENABLE  0x306D /* 使能加热器 */
#define SHT30_CMD_HEATER_DISABLE 0x3066 /* 关闭加热器 */
#define SHT30_CMD_READ_STATUS    0xF32D /* 读状态寄存器 */

/* 测量等待时间（毫秒） */
#define SHT30_MEAS_TIME_HIGH 50 /* 高重复性典型时间 */
#define SHT30_MEAS_TIME_MED  20 /* 中重复性 */
#define SHT30_MEAS_TIME_LOW  10 /* 低重复性 */

/* CRC 多项式 */
#define SHT30_CRC_POLYNOMIAL 0x31 /* X^8 + X^5 + X^4 + 1 */

/* 错误码扩展 */
#define SHT30_ETIMEOUT 2 /**< 通信超时错误 */
#define SHT30_ECRC     3 /**< CRC 校验错误 */

/* ==================== 高层 API ==================== */

/**
 * @brief  初始化 SHT30 温湿度传感器（I2C 初始化并执行软复位验证通信）
 * @retval SHT30_EOK   初始化成功
 * @retval SHT30_ERROR I2C 通信或软复位失败
 */
uint8_t sht30_init(void);

/**
 * @brief  向 SHT30 发送软复位命令并等待 1 ms 稳定
 * @retval SHT30_EOK   复位成功
 * @retval SHT30_ERROR I2C 通信失败
 */
uint8_t sht30_soft_reset(void);

/**
 * @brief  触发一次温湿度测量并读取 16 位原始采样值
 * @param[out] temp_raw 温度原始值输出指针（16 位大端换算值）
 * @param[out] humi_raw 湿度原始值输出指针（16 位大端换算值）
 * @retval SHT30_EOK   读取成功
 * @retval SHT30_ERROR I2C 通信失败
 */
uint8_t sht30_read_humiture_raw(uint16_t *temp_raw, uint16_t *humi_raw);

/**
 * @brief  执行一次温湿度测量并换算为工程单位
 * @param[out] temp_celsius 温度输出指针（单位：摄氏度）
 * @param[out] humi_percent 相对湿度输出指针（单位：%RH）
 * @retval SHT30_EOK   测量成功
 * @retval SHT30_ERROR I2C 通信失败
 */
uint8_t sht30_measure(float *temp_celsius, float *humi_percent);

#endif /* DRIVERS_SHT30_H */
