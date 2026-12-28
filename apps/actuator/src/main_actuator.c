/**
 * @file    main_actuator.c
 * @brief   执行器节点（DEVICE_ACTUATOR）主程序入口
 * @note    LoRa 在线时轮询网关下行控制指令并回传 ACK；EC11 旋钮移动通道光标，
 *          KEY1 短按翻页（与采集端/网关端保持一致），KEY1 长按本地翻转选中设备并同步上报。
 */
#include "buzzer.h"
#include "control_actuator.h"
#include "delay.h"
#include "display_actuator.h"
#include "encoder.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "stm32f10x.h"
#include "system_init.h"

#if !defined(DEVICE_ACTUATOR) || defined(DEVICE_NODE) || defined(DEVICE_GATEWAY)
#error "main_actuator.c must only be compiled for the actuator (DEVICE_ACTUATOR) target"
#endif

#define ACTUATOR_KEY_DEBOUNCE_MS 20U  /**< KEY1 消抖时长（毫秒） */
#define ACTUATOR_KEY_LONG_MS     800U /**< KEY1 长按控制判定时长（毫秒） */

/**
 * @brief  KEY1 短按/长按事件枚举
 */
typedef enum {
    ACT_KEY_NONE  = 0, /**< 无按键事件 */
    ACT_KEY_SHORT = 1, /**< 短按释放：切换 OLED 页面 */
    ACT_KEY_LONG  = 2  /**< 长按触发：翻转当前选中设备并上报同步 */
} actuator_key_event_t;

/**
 * @brief  KEY1 非阻塞消抖状态机状态
 */
typedef enum {
    ACT_KS_IDLE = 0,         /**< 空闲态 */
    ACT_KS_PRESS_DEBOUNCE,   /**< 按下消抖态 */
    ACT_KS_PRESSED,          /**< 按住等待释放或长按态 */
    ACT_KS_RELEASE_DEBOUNCE  /**< 释放消抖态 */
} actuator_key_state_t;

/**
 * @brief  旋钮光标索引到执行器设备枚举的有序映射表
 */
static const control_device_t k_actuator_devices[5] = {
    CONTROL_DEVICE_FAN,
    CONTROL_DEVICE_PUMP,
    CONTROL_DEVICE_LIGHT,
    CONTROL_DEVICE_VALVE,
    CONTROL_DEVICE_RELAY
};

/**
 * @brief  非阻塞轮询 KEY1（PB14）短按与长按事件
 * @param[in] now_ms 当前系统毫秒时间戳
 * @return 本次轮询产生的按键事件（无事件/短按翻页/长按控制）
 */
static actuator_key_event_t actuator_key1_poll(uint32_t now_ms)
{
    static actuator_key_state_t s_state = ACT_KS_IDLE;
    static uint32_t s_tick = 0U;
    static uint8_t s_long_fired = 0U;
    uint8_t pressed = (KEY1 == Bit_SET) ? 1U : 0U;

    switch (s_state)
    {
    case ACT_KS_IDLE:
        if (pressed != 0U)
        {
            s_tick = now_ms;
            s_long_fired = 0U;
            s_state = ACT_KS_PRESS_DEBOUNCE;
        }
        break;

    case ACT_KS_PRESS_DEBOUNCE:
        if ((now_ms - s_tick) >= ACTUATOR_KEY_DEBOUNCE_MS)
        {
            if (pressed != 0U)
            {
                s_tick = now_ms;
                s_state = ACT_KS_PRESSED;
            }
            else
            {
                s_state = ACT_KS_IDLE;
            }
        }
        break;

    case ACT_KS_PRESSED:
        if (pressed == 0U)
        {
            s_tick = now_ms;
            s_state = ACT_KS_RELEASE_DEBOUNCE;
        }
        else if (s_long_fired == 0U && (now_ms - s_tick) >= ACTUATOR_KEY_LONG_MS)
        {
            s_long_fired = 1U;
            return ACT_KEY_LONG;
        }
        break;

    case ACT_KS_RELEASE_DEBOUNCE:
        if ((now_ms - s_tick) >= ACTUATOR_KEY_DEBOUNCE_MS)
        {
            if (pressed == 0U)
            {
                uint8_t was_long = s_long_fired;
                s_long_fired = 0U;
                s_state = ACT_KS_IDLE;
                return (was_long == 0U) ? ACT_KEY_SHORT : ACT_KEY_NONE;
            }
            s_state = ACT_KS_PRESSED;
        }
        break;

    default:
        s_state = ACT_KS_IDLE;
        break;
    }

    return ACT_KEY_NONE;
}

/**
 * @brief  执行器节点（DEVICE_ACTUATOR）主程序入口
 * @return 永不返回（嵌入式常驻主循环）
 */
int main(void)
{
    actuator_display_status_t act_status = {0};
    uint8_t selected_idx = 0U;
    uint8_t lora_online = 0U;

    system_common_init();
    control_actuator_init();
    encoder_init();
    iwdg_feed();

    /* 探测并配置 LoRa；未接入模块时保持全部执行器安全关闭并继续运行 */
    if (transmission_lora_init() == TRANS_OK)
    {
        lora_online = 1U;
        buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
        iwdg_feed();
        transmission_lora_flush_rx();
    }

    while (1)
    {
        uint8_t page_key = 0U;
        int16_t steps;
        actuator_key_event_t key_evt;

        /* 排空底层按键事件队列，KEY1 短按/长按统一由本模块状态机处理 */
        (void)key_pop_event();
        iwdg_feed();

        steps = encoder_poll_steps();
        if (steps != 0)
        {
            int32_t next_idx = ((int32_t)selected_idx + (int32_t)steps) % 5;
            if (next_idx < 0)
            {
                next_idx += 5;
            }
            selected_idx = (uint8_t)next_idx;
        }

        key_evt = actuator_key1_poll(get_ms());
        if (key_evt == ACT_KEY_SHORT)
        {
            page_key = KEY1_PRES;
        }
        else if (key_evt == ACT_KEY_LONG)
        {
            if (control_actuator_toggle_local(k_actuator_devices[selected_idx], lora_online))
            {
                buzzer_beep_scene(BUZZER_SCENE_CLICK, BUZZER_MODE_CONTINUOUS, BUZZER_RHYTHM_NONE, 30);
            }
        }

        if (lora_online)
        {
            if (control_actuator_poll() == TRANS_ERROR)
            {
                display_error("Control error");
            }
        }

        control_actuator_get_status(&act_status);
        act_status.lora_ready = lora_online ? transmission_lora_is_ready() : 0U;
        act_status.selected_index = selected_idx;
        display_actuator_update(&act_status, page_key);
        __WFI();
    }
}
