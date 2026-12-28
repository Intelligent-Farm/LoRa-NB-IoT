/**
 * @file    encoder.h
 * @brief   EC11 旋转编码器硬件正交解码（TIM 编码器模式）驱动接口
 */
#ifndef DRIVERS_ENCODER_H
#define DRIVERS_ENCODER_H

#include <stdint.h>

/**
 * @brief  初始化 EC11 编码器 A/B 相 GPIO 与硬件定时器正交编码器接口
 */
void encoder_init(void);

/**
 * @brief  读取自上次调用以来累积的有效旋转定位格数
 * @return 有效定位格数增量（正值表示顺时针，负值表示逆时针，0 表示未满一格或无旋转）
 */
int16_t encoder_poll_steps(void);

#endif /* DRIVERS_ENCODER_H */
