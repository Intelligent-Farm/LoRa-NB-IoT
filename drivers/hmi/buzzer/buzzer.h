/**
 * @file    buzzer.h
 * @brief   有源/无源蜂鸣器场景提示音与节奏驱动接口
 */
#ifndef DRIVERS_BUZZER_H
#define DRIVERS_BUZZER_H

#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"

/* ==================== 板级引脚映射（来源：board_*.h） ==================== */

#define BUZZER_GPIO_PORT         BOARD_BUZZER_GPIO_PORT
#define BUZZER_GPIO_PIN          BOARD_BUZZER_GPIO_PIN
#define BUZZER_GPIO_CLK_ENABLE() BOARD_BUZZER_GPIO_CLK_ENABLE()

#define BUZZER_IO_WRITE(x)                                                                                                             \
    do {                                                                                                                               \
        (x) ? GPIO_WriteBit(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, Bit_SET) : GPIO_WriteBit(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, Bit_RESET); \
    } while (0)

/* ==================== 频率与场景定义 ==================== */

#define BUZZER_FREQ_LOW   500 /* 低沉提示音 */
#define BUZZER_FREQ_MID   250 /* 标准提示音 */
#define BUZZER_FREQ_HIGH  166 /* 尖锐告警音 */
#define BUZZER_FREQ_ALARM 200 /* 紧急报警音 */

typedef enum {
    BUZZER_SCENE_CLICK, /* 按键音 */
    BUZZER_SCENE_OK,    /* 成功提示 */
    BUZZER_SCENE_WARN,  /* 一般警告 */
    BUZZER_SCENE_ALARM  /* 紧急报警 */
} BuzzerScene_t;

typedef enum {
    BUZZER_MODE_CONTINUOUS,  /* 持续鸣叫 */
    BUZZER_MODE_INTERMITTENT /* 间歇鸣叫 */
} BuzzerMode_t;

typedef enum {
    BUZZER_RHYTHM_NONE,
    BUZZER_RHYTHM_FAST,   /* 急促：响 80ms，停 50ms */
    BUZZER_RHYTHM_NORMAL, /* 标准：响 150ms，停 100ms */
    BUZZER_RHYTHM_SLOW,   /* 缓慢：响 300ms，停 200ms */
    BUZZER_RHYTHM_ALARM   /* 报警：响 200ms，停 100ms */
} BuzzerRhythm_t;

#define BUZZER_EOK   0
#define BUZZER_ERROR 1

/* ==================== 对外接口 ==================== */

uint8_t buzzer_init(void);
uint8_t buzzer_power_on(void);
uint8_t buzzer_power_off(void);
void buzzer_beep_continuous(uint16_t half_us, uint16_t duration_ms);
void buzzer_beep_intermittent(uint16_t half_us, uint32_t duration_ms, BuzzerRhythm_t rhythm);
void buzzer_beep_scene(BuzzerScene_t scene, BuzzerMode_t mode, BuzzerRhythm_t rhythm, uint16_t duration_ms);

#endif /* DRIVERS_BUZZER_H */
