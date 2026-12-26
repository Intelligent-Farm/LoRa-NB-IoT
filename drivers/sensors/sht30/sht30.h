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

/* ==================== SHT30 命令定义（来源：SHT3x-DIS Datasheet Table 8~18） ==================== */

/* 单次测量命令（禁用时钟拉伸，避免 STM32F1 硬件 I2C 拉低 SCL 导致总线误判超时） */
#define SHT30_CMD_MEAS_HIGH_REP     0x2400U /**< 单次高重复性测量（无时钟拉伸，推荐） */
#define SHT30_CMD_MEAS_MED_REP      0x240BU /**< 单次中重复性测量（无时钟拉伸） */
#define SHT30_CMD_MEAS_LOW_REP      0x2416U /**< 单次低重复性测量（无时钟拉伸） */
#define SHT30_CMD_MEAS_HIGH_REP_CS  0x2C06U /**< 单次高重复性测量（使能时钟拉伸） */
#define SHT30_CMD_MEAS_MED_REP_CS   0x2C0DU /**< 单次中重复性测量（使能时钟拉伸） */
#define SHT30_CMD_MEAS_LOW_REP_CS   0x2C10U /**< 单次低重复性测量（使能时钟拉伸） */

#define SHT30_CMD_BREAK             0x3093U /**< 停止周期测量命令 */
#define SHT30_CMD_SOFT_RESET        0x30A2U /**< 软复位命令 */
#define SHT30_CMD_HEATER_ENABLE     0x306DU /**< 使能内部加热器 */
#define SHT30_CMD_HEATER_DISABLE    0x3066U /**< 关闭内部加热器 */
#define SHT30_CMD_READ_STATUS       0xF32DU /**< 读取状态寄存器 */
#define SHT30_CMD_CLEAR_STATUS      0x3041U /**< 清除状态寄存器标志位 */

/* 测量与复位等待时间（毫秒，对照 Datasheet Table 4 最大值留足 SysTick 1 ms 抖动裕量） */
#define SHT30_MEAS_TIME_HIGH        20U /**< 高重复性最大测量耗时 15 ms，留裕量取 20 ms */
#define SHT30_MEAS_TIME_MED         10U /**< 中重复性最大测量耗时 6 ms，留裕量取 10 ms */
#define SHT30_MEAS_TIME_LOW         6U  /**< 低重复性最大测量耗时 4 ms，留裕量取 6 ms */
#define SHT30_SOFT_RESET_DELAY_MS   2U  /**< 软复位最大耗时 tSR=1 ms，取 2 ms 规避 SysTick 相位抖动 */

/* CRC-8 参数（Datasheet Table 19：多项式 0x31，初值 0xFF，无反转，最终异或 0x00） */
#define SHT30_CRC_POLYNOMIAL        0x31U /**< CRC-8 多项式 X^8 + X^5 + X^4 + 1 */

/* 传感器规格书标称工作量程（Datasheet Table 1 & Table 2） */
#define SHT30_TEMP_MIN_C            (-40.0f) /**< 温度标称下限（℃） */
#define SHT30_TEMP_MAX_C            125.0f   /**< 温度标称上限（℃） */
#define SHT30_HUMI_MIN_RH           0.0f     /**< 相对湿度标称下限（%RH） */
#define SHT30_HUMI_MAX_RH           100.0f   /**< 相对湿度标称上限（%RH） */

/* ==================== 高层 API ==================== */

/**
 * @brief  初始化 SHT30 温湿度传感器（I2C 初始化并执行软复位验证通信）
 * @retval SHT30_EOK      初始化成功
 * @retval SHT30_ETIMEOUT I2C 通信超时
 * @retval SHT30_ERROR    I2C 通信或软复位失败
 */
uint8_t sht30_init(void);

/**
 * @brief  向 SHT30 发送软复位命令并等待至少 1 ms（实际延时 2 ms）进入空闲态
 * @retval SHT30_EOK      复位成功
 * @retval SHT30_ETIMEOUT I2C 通信超时
 * @retval SHT30_ERROR    I2C 通信失败
 */
uint8_t sht30_soft_reset(void);

/**
 * @brief  触发一次单次高重复性测量并读取经 CRC-8 校验的 16 位原始温湿度值
 * @param[out] temp_raw 温度原始值输出指针（16 位大端换算值）
 * @param[out] humi_raw 湿度原始值输出指针（16 位大端换算值）
 * @retval SHT30_EOK      读取且双路 CRC-8 校验通过
 * @retval SHT30_EINVAL   输出指针为空
 * @retval SHT30_ECRC     温度或湿度 CRC-8 校验失败
 * @retval SHT30_ETIMEOUT I2C 通信超时
 * @retval SHT30_ERROR    I2C 通信失败
 */
uint8_t sht30_read_humiture_raw(uint16_t *temp_raw, uint16_t *humi_raw);

/**
 * @brief  执行一次温湿度测量并换算为工程单位（含 CRC-8 与标称量程校验）
 * @param[out] temp_celsius 温度输出指针（单位：℃，有效范围 -40.0 ~ 125.0）
 * @param[out] humi_percent 相对湿度输出指针（单位：%RH，有效范围 0.0 ~ 100.0）
 * @retval SHT30_EOK      测量成功
 * @retval SHT30_EINVAL   输出指针为空
 * @retval SHT30_ECRC     CRC-8 校验失败
 * @retval SHT30_ETIMEOUT I2C 通信超时
 * @retval SHT30_ERROR    I2C 通信失败或换算结果超出传感器标称量程
 */
uint8_t sht30_measure(float *temp_celsius, float *humi_percent);

#endif /* DRIVERS_SHT30_H */
