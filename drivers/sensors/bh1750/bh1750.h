/**
 * @file    bh1750.h
 * @brief   BH1750光照传感器驱动头文件
 * @author  Lora项目组
 * @date    2024-01-15
 * @version 1.0.0
 */

#ifndef DRIVERS_BH1750_H
#define DRIVERS_BH1750_H

#include "bh1750_i2c.h"
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "i2c.h"

/* 板级引脚映射（来源：board_node.h） */
#define BH1750_ADDR_GPIO_PORT         BOARD_BH1750_ADDR_GPIO_PORT
#define BH1750_ADDR_GPIO_PIN          BOARD_BH1750_ADDR_GPIO_PIN
#define BH1750_ADDR_GPIO_CLK_ENABLE() BOARD_BH1750_ADDR_GPIO_CLK_ENABLE()

/* IO 操作 */
#define BH1750_ADDR(x)                                                                                                                                     \
    do {                                                                                                                                                   \
        (x) ? GPIO_WriteBit(BH1750_ADDR_GPIO_PORT, BH1750_ADDR_GPIO_PIN, Bit_SET) : GPIO_WriteBit(BH1750_ADDR_GPIO_PORT, BH1750_ADDR_GPIO_PIN, Bit_RESET); \
    } while (0)

/* 命令定义 */
#define BH1750_CMD_POWER_DOWN  0x00 /* 断电 */
#define BH1750_CMD_POWER_ON    0x01 /* 通电 */
#define BH1750_CMD_RESET       0x07 /* 复位数据寄存器 */
#define BH1750_CMD_CONT_H_RES  0x10 /* 连续高分辨率模式 (1 lx) */
#define BH1750_CMD_CONT_H_RES2 0x11 /* 连续高分辨率模式2 (0.5 lx) */
#define BH1750_CMD_CONT_L_RES  0x13 /* 连续低分辨率模式 (4 lx) */
#define BH1750_CMD_ONE_H_RES   0x20 /* 一次高分辨率模式 */
#define BH1750_CMD_ONE_H_RES2  0x21 /* 一次高分辨率模式2 */
#define BH1750_CMD_ONE_L_RES   0x23 /* 一次低分辨率模式 */

/* 测量时间（毫秒） */
#define BH1750_MEAS_TIME_H_RES  180 /* 高分辨率模式最大测量时间 */
#define BH1750_MEAS_TIME_H_RES2 180 /* 高分辨率模式2最大测量时间 */
#define BH1750_MEAS_TIME_L_RES  24  /* 低分辨率模式最大测量时间 */

/**
 * @brief  BH1750 测量模式枚举
 */
typedef enum {
    BH1750_MODE_CONT_H_RES = 0, /**< 连续高分辨率模式（1 lx，120 ms） */
    BH1750_MODE_CONT_H_RES2,    /**< 连续高分辨率模式 2（0.5 lx，120 ms） */
    BH1750_MODE_CONT_L_RES,     /**< 连续低分辨率模式（4 lx，16 ms） */
    BH1750_MODE_ONE_H_RES,      /**< 单次高分辨率模式 */
    BH1750_MODE_ONE_H_RES2,     /**< 单次高分辨率模式 2 */
    BH1750_MODE_ONE_L_RES       /**< 单次低分辨率模式 */
} BH1750_Mode_t;

/**
 * @brief  BH1750 设备描述结构体
 */
typedef struct {
    I2C_TypeDef *I2Cx;  /**< 使用的 I2C 外设句柄 */
    uint8_t addr;       /**< 从机 8 位左对齐地址 */
    BH1750_Mode_t mode; /**< 当前测量模式 */
    float lux;          /**< 最新光照值（lx） */
} BH1750_Dev_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化 BH1750 光照传感器并设为连续高分辨率模式
 * @retval BH1750_EOK   初始化成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_init(void);

/**
 * @brief  发送 BH1750 上电命令
 * @retval BH1750_EOK   命令发送成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_power_on(void);

/**
 * @brief  发送 BH1750 断电命令（进入低功耗待机模式）
 * @retval BH1750_EOK   命令发送成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_power_down(void);

/**
 * @brief  复位 BH1750 内部数据寄存器
 * @retval BH1750_EOK   命令发送成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_reset(void);

/**
 * @brief  设置 BH1750 测量模式
 * @param[in] mode 目标测量模式枚举
 * @retval BH1750_EOK    模式设置成功
 * @retval BH1750_EINVAL 无效的测量模式参数
 * @retval BH1750_ERROR  I2C 通信失败
 */
uint8_t bh1750_set_mode(BH1750_Mode_t mode);

/**
 * @brief  读取当前光照强度值（单次模式下会自动等待转换完成）
 * @param[out] lux 光照强度输出指针（单位：lux）
 * @retval BH1750_EOK   读取成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_read_lux(float *lux);

/**
 * @brief  测量光照强度（优先复用连续高分辨率模式以避免每次阻塞 180 ms）
 * @param[out] lux 光照强度输出指针（单位：lux）
 * @retval BH1750_EOK   测量成功
 * @retval BH1750_ERROR I2C 通信失败
 */
uint8_t bh1750_measure(float *lux);

#endif /* DRIVERS_BH1750_H */
