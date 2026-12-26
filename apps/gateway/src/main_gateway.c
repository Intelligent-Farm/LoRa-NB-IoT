/**
 * @file    main_gateway.c
 * @brief   网关端（DEVICE_GATEWAY）主程序入口（含 W25Q64 断网离线缓存与复网断点续传）
 */
#include "app_config.h"
#include "buzzer.h"
#include "control_gateway.h"
#include "delay.h"
#include "display_gateway.h"
#include "iwdg.h"
#include "key.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"
#include "offline_queue.h"
#include "stm32f10x.h"
#include "system_init.h"
#include "transmission.h"
#include "w25q64.h"

#if !defined(DEVICE_GATEWAY) || defined(DEVICE_NODE) || defined(DEVICE_ACTUATOR)
#error "main_gateway.c must only be compiled for the gateway (DEVICE_GATEWAY) target"
#endif

#define GATEWAY_VALID_UNIX_MIN        1700000000UL /**< 判定 Unix 时间戳已同步网络时钟的合理下界 */
#define GATEWAY_UNSYNCED_FALLBACK_GAP 30UL         /**< 跨重启无时间戳旧缓存回填到首次授时前的安全间隔（秒） */

static uint32_t s_rtc_unix_base = 0UL;   /**< 最近一次同步到的真实 Unix 时间戳锚点 */
static uint32_t s_rtc_tick_base = 0UL;   /**< 与 s_rtc_unix_base 对应的系统毫秒计时值 */
static uint32_t s_first_sync_unix = 0UL; /**< 本次上电首次完成网络授时的 Unix 时间戳 */

/** @brief W25Q64 底层 Flash 读写擦操作回调表（注入 offline_queue） */
static const offline_flash_ops_t k_w25q64_ops = {
    w25q64_read,
    w25q64_write,
    w25q64_erase_sector};

/**
 * @brief  初始化网关外部 W25Q64 闪存与离线环形缓存队列，并在 OLED 提示自检结果
 */
static void gateway_storage_init(void)
{
    uint8_t flash_ret;

    iwdg_feed();
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT);
    oled_set_cursor(&oled, 16, 26);
    oled_draw_string(&oled, "Init W25Q64...");
    oled_send_buffer(&oled);

    flash_ret = w25q64_init();
    if (flash_ret == W25Q64_EOK &&
        offline_queue_init(&k_w25q64_ops, APP_OFFLINE_CACHE_BASE_ADDR,
                           APP_OFFLINE_CACHE_SECTOR_COUNT) == OFFLINE_QUEUE_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 20, 20);
        oled_draw_string(&oled, "W25Q64 OK!");
        oled_set_cursor(&oled, 10, 38);
        oled_printf(&oled, "ID: 0x%06lX", (unsigned long)w25q64_get_last_jedec_id());
        oled_set_cursor(&oled, 10, 56);
        oled_printf(&oled, "Buf: %u", (unsigned int)offline_queue_count());
        oled_send_buffer(&oled);
        delay_ms(600);
    }
    else
    {
        /* Flash 未接或异常时平滑降级并展示实测 ID，便于快速定位接线或供电问题 */
        oled_clear(&oled);
        oled_set_cursor(&oled, 16, 20);
        oled_draw_string(&oled, "W25Q64 Err!");
        oled_set_cursor(&oled, 8, 38);
        oled_printf(&oled, "ID: 0x%06lX", (unsigned long)w25q64_get_last_jedec_id());
        oled_set_cursor(&oled, 8, 56);
        oled_printf(&oled, "MD: 0x%04X", (unsigned int)w25q64_get_last_mfr_dev_id());
        oled_send_buffer(&oled);
        delay_ms(1200);
    }
    iwdg_feed();
    oled_clear(&oled);
}

/**
 * @brief  获取当前实时 Unix 时间戳（在线时优先读 NB-IoT 时钟并刷新本地锚点，离线时按锚点推算）
 * @param[in]  nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 * @param[out] out_unix  Unix 时间戳输出指针（单位：秒）
 * @retval 1 输出有效 Unix 时间戳
 * @retval 0 尚未完成首次网络授时
 */
static uint8_t gateway_resolve_unix_time(uint8_t nb_online, uint32_t *out_unix)
{
    uint32_t live_ts = 0UL;

    if (out_unix == NULL)
    {
        return 0U;
    }

    if (nb_online && nbiot_get_timestamp(&live_ts) == NBIOT_EOK &&
        live_ts >= GATEWAY_VALID_UNIX_MIN)
    {
        s_rtc_unix_base = live_ts;
        s_rtc_tick_base = get_ms();
        if (s_first_sync_unix < GATEWAY_VALID_UNIX_MIN)
        {
            s_first_sync_unix = live_ts;
        }
        *out_unix = live_ts;
        return 1U;
    }

    if (s_rtc_unix_base >= GATEWAY_VALID_UNIX_MIN)
    {
        uint32_t delta_sec = (uint32_t)(get_ms() - s_rtc_tick_base) / 1000UL;
        *out_unix = s_rtc_unix_base + delta_sec;
        return 1U;
    }

    return 0U;
}

/**
 * @brief  NB-IoT 恢复在线时按节流周期逐条补传 W25Q64 中积压的离线历史数据
 * @param[in]     nb_online     当前 NB-IoT 在线状态（1：在线，0：离线）
 * @param[in,out] last_flush_ms 上次尝试补传的系统毫秒时刻指针
 * @retval 1 本拍成功补传并出队 1 条历史记录
 * @retval 0 本拍无补传动作或补传失败
 */
static uint8_t gateway_flush_one_cached(uint8_t nb_online, uint32_t *last_flush_ms)
{
    sensor_data_t cached_data;
    uint32_t now_ms;

    if (!nb_online || !offline_queue_is_ready() || offline_queue_count() == 0U ||
        last_flush_ms == NULL)
    {
        return 0U;
    }

    now_ms = get_ms();
    if ((uint32_t)(now_ms - *last_flush_ms) < APP_OFFLINE_FLUSH_INTERVAL_MS)
    {
        return 0U;
    }
    *last_flush_ms = now_ms;

    if (offline_queue_peek(&cached_data) != OFFLINE_QUEUE_EOK)
    {
        return 0U;
    }

    /* 若该条记录缓存于首次网络授时之前，严禁直接赋予当前 now_unix（否则会与实时帧交错成锯齿）：
     * 1) 同一次上电期间缓存的记录带有相对开机秒数（1 + uptime_sec），按当前时钟精确反推历史采集时刻；
     * 2) 跨断电遗留的无时间戳旧记录（0 或来自更早开机周期），按剩余条数单调排布在首次授时之前。 */
    if (cached_data.timestamp < GATEWAY_VALID_UNIX_MIN)
    {
        uint32_t now_unix = 0UL;
        uint32_t now_uptime_sec = get_ms() / 1000UL;
        if (!gateway_resolve_unix_time(1U, &now_unix))
        {
            return 0U;
        }
        if (cached_data.timestamp > 0UL && (cached_data.timestamp - 1UL) <= now_uptime_sec)
        {
            uint32_t age_sec = now_uptime_sec - (cached_data.timestamp - 1UL);
            cached_data.timestamp = now_unix - age_sec;
        }
        else
        {
            uint32_t anchor = (s_first_sync_unix >= GATEWAY_VALID_UNIX_MIN) ? s_first_sync_unix : now_unix;
            uint32_t step_sec = APP_NODE_SEND_INTERVAL_MS / 1000UL;
            uint32_t remain = (uint32_t)offline_queue_count();
            if (step_sec == 0UL)
            {
                step_sec = 3UL;
            }
            cached_data.timestamp = anchor - GATEWAY_UNSYNCED_FALLBACK_GAP - (remain * step_sec);
        }
    }

    if (transmission_nbiot_send(&cached_data) == TRANS_OK)
    {
        (void)offline_queue_pop();
        return 1U;
    }

    return 0U;
}

/**
 * @brief  网关端（DEVICE_GATEWAY）主程序入口
 * @return 永不返回（嵌入式常驻主循环）
 */
int main(void)
{
    sensor_data_t display_data = {0};
    comm_status_t comm_status = {0};
    control_ack_t control_ack = {CONTROL_DEVICE_UNKNOWN, CONTROL_STATE_OFF, 0U};
    uint32_t last_flush_ms = 0UL;
    uint32_t boot_ts = 0UL;

    system_common_init();

    /* 初始化通信与外部存储模块 */
    transmission_lora_init();
    iwdg_feed();
    gateway_storage_init();
    iwdg_feed();
    transmission_nbiot_init();
    iwdg_feed();

    /* 开机联网成功后立即同步一次本地软件 RTC 锚点，确保后续断网期间离线时间戳准确 */
    (void)gateway_resolve_unix_time(g_nb_mqtt_connected, &boot_ts);

    buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_SLOW, 1000);
    iwdg_feed();

    /* 清空 NB-IoT 入网期间 LoRa 串口累积的旧帧/半帧，避免进入主循环首拍误报 Parse Error */
    transmission_lora_flush_rx();

    while (1)
    {
        uint8_t key_val = key_pop_event();
        uint8_t nb_maint;
        uint8_t lora_recv_status;

        /* 0. 主循环喂狗 */
        iwdg_feed();

        /* 1. 先处理控制指令转发与待上报 ACK，再执行可能等待 AT 应答的状态查询 */
        if (control_gateway_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        /* 2. NB-IoT 掉线或连续发送失败时，按节流周期自动重连 */
        nb_maint = transmission_nbiot_maintain();
        if (nb_maint == TRANS_OK || nb_maint == TRANS_ERROR)
        {
            display_force_refresh();
        }

        /* 3. 获取底层通信与离线缓存状态（含节流 CSQ） */
        comm_status = get_comm_status();

        /* 4. 统一接收 LoRa 上行帧（自动区分传感器数据帧与控制执行 ACK 回执帧） */
        lora_recv_status = transmission_lora_receive_uplink(&display_data, &control_ack);

        if (lora_recv_status == TRANS_RECV_OK)
        {
            uint32_t unix_timestamp = 0UL;
            uint8_t nbiot_send_status;

            display_gateway_update(&display_data, &comm_status, key_val);
            buzzer_beep_scene(BUZZER_SCENE_OK, BUZZER_MODE_INTERMITTENT, BUZZER_RHYTHM_FAST, 200);

            if (gateway_resolve_unix_time(comm_status.nbiot_connected, &unix_timestamp))
            {
                display_data.timestamp = unix_timestamp;
            }
            else
            {
                /* 尚未首次授时时记录相对开机秒数（1 + uptime_sec），联网补传时可精确还原历史时刻 */
                display_data.timestamp = 1UL + (get_ms() / 1000UL);
            }

            nbiot_send_status = transmission_nbiot_send(&display_data);
            if (nbiot_send_status != TRANS_OK)
            {
                /* 在线发布失败或处于断网态时，自动落盘至 W25Q64 待复网后补传 */
                if (offline_queue_is_ready() && offline_queue_push(&display_data) == OFFLINE_QUEUE_EOK)
                {
                    comm_status = get_comm_status();
                    display_force_refresh();
                    display_gateway_update(&display_data, &comm_status, 0U);
                }
                else
                {
                    display_error("NB Send Fail");
                }
            }
        }
        else if (lora_recv_status == TRANS_RECV_ACK)
        {
            /* 收到远端控制执行回执 ACK，入队并通过 NB-IoT 回传至云端 farm/control/ack */
            control_gateway_enqueue_ack(&control_ack);
            buzzer_beep_scene(BUZZER_SCENE_CLICK, BUZZER_MODE_CONTINUOUS, BUZZER_RHYTHM_NONE, 80);
            display_gateway_update(&display_data, &comm_status, key_val);
        }
        else if (lora_recv_status == TRANS_RECV_PARSE_ERROR)
        {
            display_error("Parse Error");
        }
        else
        {
            /* 线路空闲且 NB-IoT 在线时，按节流周期逐条补传 W25Q64 历史离线记录 */
            if (gateway_flush_one_cached(comm_status.nbiot_connected, &last_flush_ms))
            {
                comm_status = get_comm_status();
                display_force_refresh();
            }
            display_gateway_update(&display_data, &comm_status, key_val);
        }

        /* 5. 处理查询/上传期间缓存的指令与刚入队的控制回执 ACK */
        if (control_gateway_poll() == TRANS_ERROR)
        {
            display_error("Control error");
        }

        __WFI();
    }
}
