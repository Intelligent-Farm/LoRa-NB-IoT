/**
 * @file    storage.c
 * @brief   网关端外部 W25Q64 离线缓存、软件 RTC 时间锚点与复网断点续传实现
 */
#include "storage.h"
#include "app_config.h"
#include "delay.h"
#include "display.h"
#include "iwdg.h"
#include "nbiot_transmission.h"
#include "offline_queue.h"
#include "w25q64.h"
#include <stddef.h>

/* ==================== 内部常量与模块状态 ==================== */

#define STORAGE_VALID_UNIX_MIN         1700000000UL /**< 判定 Unix 时间戳已同步网络时钟的合理下界 */
#define STORAGE_UNSYNCED_FALLBACK_GAP  30UL         /**< 跨重启无时间戳旧缓存回填到首次授时前的安全间隔（秒） */
#define STORAGE_RTC_RESYNC_INTERVAL_MS 300000UL     /**< 已授时后软件 RTC 重新向 NB-IoT 校准的周期（5 分钟） */

static uint32_t s_rtc_unix_base = 0UL;   /**< 最近一次同步到的真实 Unix 时间戳锚点 */
static uint32_t s_rtc_tick_base = 0UL;   /**< 与 s_rtc_unix_base 对应的系统毫秒计时值 */
static uint32_t s_first_sync_unix = 0UL; /**< 本次上电首次完成网络授时的 Unix 时间戳 */
static uint32_t s_last_flush_ms = 0UL;   /**< 上次尝试补传离线记录的系统毫秒时刻 */

/** @brief W25Q64 底层 Flash 读写擦操作回调表（注入 offline_queue） */
static const offline_flash_ops_t k_w25q64_ops = {
    w25q64_read,
    w25q64_write,
    w25q64_erase_sector};

/* ==================== 内部辅助：时间解析与历史时间戳修复 ==================== */

/**
 * @brief  获取当前实时 Unix 时间戳（在线时优先读 NB-IoT 时钟并刷新本地锚点，离线时按锚点推算）
 * @param[in]  nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 * @param[out] out_unix  Unix 时间戳输出指针（单位：秒）
 * @retval 1 输出有效 Unix 时间戳
 * @retval 0 尚未完成首次网络授时
 */
static uint8_t storage_resolve_unix_time(uint8_t nb_online, uint32_t *out_unix)
{
    uint32_t live_ts = 0UL;

    if (out_unix == NULL)
    {
        return 0U;
    }

    /* 已完成授时且处于 5 分钟校准周期内时，直接由本地软件 RTC 推算，避免每 3 秒阻塞查询 AT+CCLK? */
    if (s_rtc_unix_base >= STORAGE_VALID_UNIX_MIN)
    {
        uint32_t elapsed_ms = (uint32_t)(get_ms() - s_rtc_tick_base);
        if (!nb_online || elapsed_ms < STORAGE_RTC_RESYNC_INTERVAL_MS)
        {
            *out_unix = s_rtc_unix_base + (elapsed_ms / 1000UL);
            return 1U;
        }
    }

    if (nb_online && nbiot_get_timestamp(&live_ts) == NBIOT_EOK &&
        live_ts >= STORAGE_VALID_UNIX_MIN)
    {
        s_rtc_unix_base = live_ts;
        s_rtc_tick_base = get_ms();
        if (s_first_sync_unix < STORAGE_VALID_UNIX_MIN)
        {
            s_first_sync_unix = live_ts;
        }
        *out_unix = live_ts;
        return 1U;
    }

    if (s_rtc_unix_base >= STORAGE_VALID_UNIX_MIN)
    {
        uint32_t delta_sec = (uint32_t)(get_ms() - s_rtc_tick_base) / 1000UL;
        *out_unix = s_rtc_unix_base + delta_sec;
        return 1U;
    }

    return 0U;
}

/**
 * @brief  修复首次网络授时之前缓存记录的占位时间戳，防止补传帧与实时帧在时间轴上交错
 * @param[in,out] data 待校验并修复时间戳的缓存传感器数据指针
 * @retval 1 时间戳已有效或修复成功
 * @retval 0 尚未完成首次网络授时，暂无法修复
 */
static uint8_t storage_repair_timestamp(sensor_data_t *data)
{
    uint32_t now_unix = 0UL;
    uint32_t now_uptime_sec;

    if (data == NULL)
    {
        return 0U;
    }

    if (data->timestamp >= STORAGE_VALID_UNIX_MIN)
    {
        return 1U;
    }

    /* 若该条记录缓存于首次网络授时之前，严禁直接赋予当前 now_unix（否则会与实时帧交错成锯齿）：
     * 1) 同一次上电期间缓存的记录带有相对开机秒数（1 + uptime_sec），按当前时钟精确反推历史采集时刻；
     * 2) 跨断电遗留的无时间戳旧记录（0 或来自更早开机周期），按剩余条数单调排布在首次授时之前。 */
    if (!storage_resolve_unix_time(1U, &now_unix))
    {
        return 0U;
    }

    now_uptime_sec = get_ms() / 1000UL;
    if (data->timestamp > 0UL && (data->timestamp - 1UL) <= now_uptime_sec)
    {
        uint32_t age_sec = now_uptime_sec - (data->timestamp - 1UL);
        data->timestamp = now_unix - age_sec;
    }
    else
    {
        uint32_t anchor = (s_first_sync_unix >= STORAGE_VALID_UNIX_MIN) ? s_first_sync_unix : now_unix;
        uint32_t step_sec = APP_NODE_SEND_INTERVAL_MS / 1000UL;
        uint32_t remain = (uint32_t)offline_queue_count();
        if (step_sec == 0UL)
        {
            step_sec = 3UL;
        }
        data->timestamp = anchor - STORAGE_UNSYNCED_FALLBACK_GAP - (remain * step_sec);
    }

    return 1U;
}

/* ==================== 对外接口实现 ==================== */

uint8_t storage_init(void)
{
    uint8_t flash_ret;
    uint8_t ready = 0U;

    s_last_flush_ms = 0UL;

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
        ready = 1U;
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

    return ready ? STORAGE_OK : STORAGE_ERROR;
}

uint8_t storage_sync_time(uint8_t nb_online)
{
    uint32_t unix_ts = 0UL;

    return storage_resolve_unix_time(nb_online, &unix_ts) ? STORAGE_OK : STORAGE_ERROR;
}

void storage_stamp_timestamp(sensor_data_t *data, uint8_t nb_online)
{
    uint32_t unix_timestamp = 0UL;

    if (data == NULL)
    {
        return;
    }

    if (storage_resolve_unix_time(nb_online, &unix_timestamp))
    {
        data->timestamp = unix_timestamp;
    }
    else
    {
        /* 尚未首次授时时记录相对开机秒数（1 + uptime_sec），联网补传时可精确还原历史时刻 */
        data->timestamp = 1UL + (get_ms() / 1000UL);
    }
}

uint8_t storage_cache_push(const sensor_data_t *data)
{
    if (data == NULL || !offline_queue_is_ready())
    {
        return STORAGE_ERROR;
    }

    return (offline_queue_push(data) == OFFLINE_QUEUE_EOK) ? STORAGE_OK : STORAGE_ERROR;
}

uint8_t storage_flush_poll(uint8_t nb_online)
{
    sensor_data_t cached_data;
    uint32_t now_ms;

    if (!nb_online || !offline_queue_is_ready() || offline_queue_count() == 0U)
    {
        return STORAGE_IDLE;
    }

    now_ms = get_ms();
    if ((uint32_t)(now_ms - s_last_flush_ms) < APP_OFFLINE_FLUSH_INTERVAL_MS)
    {
        return STORAGE_IDLE;
    }
    s_last_flush_ms = now_ms;

    if (offline_queue_peek(&cached_data) != OFFLINE_QUEUE_EOK)
    {
        return STORAGE_ERROR;
    }

    if (!storage_repair_timestamp(&cached_data))
    {
        return STORAGE_IDLE;
    }

    if (transmission_nbiot_send(&cached_data) == TRANS_OK)
    {
        (void)offline_queue_pop();
        return STORAGE_OK;
    }

    return STORAGE_ERROR;
}

storage_status_t storage_get_status(void)
{
    storage_status_t status;

    status.ready = offline_queue_is_ready();
    status.count = offline_queue_count();
    status.jedec_id = w25q64_get_last_jedec_id();

    return status;
}

const offline_flash_ops_t *storage_get_flash_ops(void)
{
    return offline_queue_is_ready() ? &k_w25q64_ops : NULL;
}
