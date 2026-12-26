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

#define BUZZER_FREQ_LOW   500 /**< 低沉提示音半周期（微秒） */
#define BUZZER_FREQ_MID   250 /**< 标准提示音半周期（微秒） */
#define BUZZER_FREQ_HIGH  166 /**< 尖锐告警音半周期（微秒） */
#define BUZZER_FREQ_ALARM 200 /**< 紧急报警音半周期（微秒） */

/**
 * @brief  蜂鸣器发声场景类型
 */
typedef enum {
    BUZZER_SCENE_CLICK, /**< 按键音 */
    BUZZER_SCENE_OK,    /**< 成功提示 */
    BUZZER_SCENE_WARN,  /**< 一般警告 */
    BUZZER_SCENE_ALARM  /**< 紧急报警 */
} BuzzerScene_t;

/**
 * @brief  蜂鸣器发声模式
 */
typedef enum {
    BUZZER_MODE_CONTINUOUS,  /**< 持续鸣叫 */
    BUZZER_MODE_INTERMITTENT /**< 间歇鸣叫 */
} BuzzerMode_t;

/**
 * @brief  蜂鸣器间歇鸣叫节奏
 */
typedef enum {
    BUZZER_RHYTHM_NONE,   /**< 无节奏 */
    BUZZER_RHYTHM_FAST,   /**< 急促：响 80 ms，停 50 ms */
    BUZZER_RHYTHM_NORMAL, /**< 标准：响 150 ms，停 100 ms */
    BUZZER_RHYTHM_SLOW,   /**< 缓慢：响 300 ms，停 200 ms */
    BUZZER_RHYTHM_ALARM   /**< 报警：响 200 ms，停 100 ms */
} BuzzerRhythm_t;

#define BUZZER_EOK   0 /**< 操作成功 */
#define BUZZER_ERROR 1 /**< 操作失败 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化蜂鸣器 GPIO 并执行短鸣自检
 * @retval BUZZER_EOK 初始化成功
 */
uint8_t buzzer_init(void);

/**
 * @brief  开启蜂鸣器（拉低驱动引脚）
 * @retval BUZZER_EOK 操作成功
 */
uint8_t buzzer_power_on(void);

/**
 * @brief  关闭蜂鸣器（拉高驱动引脚）
 * @retval BUZZER_EOK 操作成功
 */
uint8_t buzzer_power_off(void);

/**
 * @brief  按指定半周期方波持续鸣叫指定时长（阻塞）
 * @param[in] half_us     方波半周期时长（单位：微秒，决定音调频率）
 * @param[in] duration_ms 鸣叫总时长（单位：毫秒）
 */
void buzzer_beep_continuous(uint16_t half_us, uint16_t duration_ms);

/**
 * @brief  按指定节奏间歇鸣叫（阻塞）
 * @param[in] half_us     方波半周期时长（单位：微秒，决定音调频率）
 * @param[in] duration_ms 总持续时间（单位：毫秒）
 * @param[in] rhythm      间歇鸣叫节奏枚举
 * @note   阻塞执行，适用于警告或报警提示场景
 */
void buzzer_beep_intermittent(uint16_t half_us, uint32_t duration_ms, BuzzerRhythm_t rhythm);

/**
 * @brief  按预设业务场景自动匹配音调并发声（阻塞）
 * @param[in] scene       发声场景类型
 * @param[in] mode        发声模式（持续/间歇）
 * @param[in] rhythm      间歇节奏（仅 mode 为 BUZZER_MODE_INTERMITTENT 时生效）
 * @param[in] duration_ms 总持续时间（单位：毫秒）
 */
void buzzer_beep_scene(BuzzerScene_t scene, BuzzerMode_t mode, BuzzerRhythm_t rhythm, uint16_t duration_ms);

#endif /* DRIVERS_BUZZER_H */
