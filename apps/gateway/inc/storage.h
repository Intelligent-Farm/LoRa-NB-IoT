/**
 * @file    storage.h
 * @brief   网关端外部 W25Q64 离线缓存、软件 RTC 授时锚点与复网断点续传接口
 */
#ifndef APP_STORAGE_H
#define APP_STORAGE_H

#include <stdint.h>
#include "offline_queue.h"
#include "sensor_data.h"

/* ==================== 存储状态码 ==================== */

#define STORAGE_OK    0U /**< 操作成功（初始化就绪、授时/入队成功或本拍补传成功） */
#define STORAGE_ERROR 1U /**< 硬件未就绪、参数非法或读写/发送失败 */
#define STORAGE_IDLE  2U /**< 当前离线、队列为空、未授时或处于补传节流冷却期 */

/* ==================== 存储状态快照 ==================== */

/**
 * @brief  网关外部存储与离线缓存状态快照
 */
typedef struct
{
    uint8_t ready;     /**< 外部 W25Q64 与离线缓存队列就绪标志（1：就绪，0：未接入或异常） */
    uint16_t count;    /**< 当前积压待补传的离线记录条数 */
    uint32_t jedec_id; /**< 最近一次初始化自检读取到的 24 位 JEDEC ID */
} storage_status_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化网关外部 W25Q64 闪存与离线环形缓存队列，并在 OLED 显示自检结果
 * @retval STORAGE_OK    W25Q64 与离线队列均初始化就绪
 * @retval STORAGE_ERROR Flash 通信异常或队列初始化失败（允许平滑降级运行）
 */
uint8_t storage_init(void);

/**
 * @brief  同步网关本地软件 RTC Unix 时间戳锚点
 * @param[in] nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 * @retval STORAGE_OK    已获取或已具备有效的 Unix 时间基准
 * @retval STORAGE_ERROR 尚未完成首次网络授时
 */
uint8_t storage_sync_time(uint8_t nb_online);

/**
 * @brief  为新收到的传感器数据包打上时间戳（优先真实 Unix 时间，未授时前写入相对开机秒数占位）
 * @param[in,out] data      待写入 timestamp 字段的传感器数据指针
 * @param[in]     nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 */
void storage_stamp_timestamp(sensor_data_t *data, uint8_t nb_online);

/**
 * @brief  将发送失败或断网期间的传感器数据落盘写入 W25Q64 离线缓存队列
 * @param[in] data 待缓存的传感器数据指针
 * @retval STORAGE_OK    写入离线队列成功
 * @retval STORAGE_ERROR 队列未就绪、参数非法或底层 Flash 写入失败
 */
uint8_t storage_cache_push(const sensor_data_t *data);

/**
 * @brief  复网后按节流周期逐条补传 W25Q64 中积压的历史离线记录（自动回填授时前记录的时间戳）
 * @param[in] nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 * @retval STORAGE_OK    本拍成功补传并出队 1 条历史记录
 * @retval STORAGE_IDLE  当前离线、队列为空、未完成首次授时或处于节流冷却期
 * @retval STORAGE_ERROR 读取队列或 NB-IoT 发布失败（记录保留在队首待后续重试）
 */
uint8_t storage_flush_poll(uint8_t nb_online);

/**
 * @brief  获取网关离线存储的综合状态快照（就绪标志、积压条数、JEDEC ID）
 * @return 离线存储状态结构体 storage_status_t
 */
storage_status_t storage_get_status(void);

/**
 * @brief  获取底层 W25Q64 Flash 读写擦操作回调表（供边缘联动规则持久化复用）
 * @return W25Q64 就绪时返回静态操作表指针；未就绪时返回 NULL
 */
const offline_flash_ops_t *storage_get_flash_ops(void);

#endif /* APP_STORAGE_H */
