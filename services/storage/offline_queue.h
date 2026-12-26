/**
 * @file    offline_queue.h
 * @brief   基于外部 NOR Flash 的掉电安全传感数据离线环形缓存队列接口
 * @note    纯 C99 实现，通过函数指针注入底层 Flash 读写擦操作，支持宿主机全模拟测试。
 */
#ifndef SERVICES_OFFLINE_QUEUE_H
#define SERVICES_OFFLINE_QUEUE_H

#include <stdint.h>
#include "sensor_data.h"

/* ==================== 几何常量与返回码 ==================== */

#define OFFLINE_QUEUE_SECTOR_SIZE      4096U /**< NOR Flash 擦除扇区大小（字节） */
#define OFFLINE_QUEUE_SLOT_SIZE        64U   /**< 单条缓存槽位大小（字节，整除 256B 页与 4KB 扇区） */
#define OFFLINE_QUEUE_SLOTS_PER_SECTOR (OFFLINE_QUEUE_SECTOR_SIZE / OFFLINE_QUEUE_SLOT_SIZE) /**< 每扇区槽位数（64） */

#define OFFLINE_QUEUE_EOK    0U /**< 操作成功 */
#define OFFLINE_QUEUE_EMPTY  1U /**< 队列为空，无待补传记录 */
#define OFFLINE_QUEUE_EINVAL 2U /**< 参数非法或配置无效 */
#define OFFLINE_QUEUE_EIO    3U /**< 底层 Flash 读/写/擦除失败 */

/**
 * @brief  底层 NOR Flash 操作接口回调表（返回 0 表示成功，非 0 表示失败）
 */
typedef struct
{
    uint8_t (*read)(uint32_t addr, uint8_t *buf, uint32_t len);        /**< 读取任意字节接口 */
    uint8_t (*write)(uint32_t addr, const uint8_t *buf, uint32_t len); /**< 写入数据接口（支持 1->0 编程） */
    uint8_t (*erase_sector)(uint32_t addr);                            /**< 4 KB 扇区擦除接口 */
} offline_flash_ops_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化离线缓存队列并扫描 Flash 恢复掉电前未补传的历史记录
 * @param[in] ops          底层 Flash 操作回调表指针
 * @param[in] base_addr    队列起始 Flash 地址（须 4 KB 对齐）
 * @param[in] sector_count 队列占用扇区数（至少 2 个扇区以支持环形回卷擦除）
 * @retval OFFLINE_QUEUE_EOK    初始化与恢复成功
 * @retval OFFLINE_QUEUE_EINVAL 参数非法或地址未按 4 KB 对齐
 * @retval OFFLINE_QUEUE_EIO    扫描 Flash 过程中发生读取错误
 */
uint8_t offline_queue_init(const offline_flash_ops_t *ops, uint32_t base_addr, uint16_t sector_count);

/**
 * @brief  将一条有效传感器数据追加写入 Flash 离线队列（写满自动覆盖最旧扇区）
 * @param[in] data 待缓存的传感器数据指针（data_valid 须为 1）
 * @retval OFFLINE_QUEUE_EOK    写入成功
 * @retval OFFLINE_QUEUE_EINVAL 队列未初始化、指针为空或数据无效
 * @retval OFFLINE_QUEUE_EIO    Flash 擦除或写入失败
 */
uint8_t offline_queue_push(const sensor_data_t *data);

/**
 * @brief  读取队首最旧一条尚未补传的传感器数据（不标记已发送）
 * @param[out] out_data 传感器数据输出指针
 * @retval OFFLINE_QUEUE_EOK    读取成功
 * @retval OFFLINE_QUEUE_EMPTY  当前无待补传数据
 * @retval OFFLINE_QUEUE_EINVAL 队列未初始化或输出指针为空
 * @retval OFFLINE_QUEUE_EIO    Flash 读取失败
 */
uint8_t offline_queue_peek(sensor_data_t *out_data);

/**
 * @brief  提交队首记录为已补传（原地将 ack_flag 由 0xFF 置为 0x00 并推进读指针）
 * @retval OFFLINE_QUEUE_EOK    提交成功
 * @retval OFFLINE_QUEUE_EMPTY  当前无待提交记录
 * @retval OFFLINE_QUEUE_EINVAL 队列未初始化
 * @retval OFFLINE_QUEUE_EIO    Flash 写入失败
 */
uint8_t offline_queue_pop(void);

/**
 * @brief  清空整个离线缓存区域（擦除全部已分配扇区并重置队列状态）
 * @retval OFFLINE_QUEUE_EOK    清空成功
 * @retval OFFLINE_QUEUE_EINVAL 队列未初始化
 * @retval OFFLINE_QUEUE_EIO    Flash 擦除失败
 */
uint8_t offline_queue_clear(void);

/**
 * @brief  查询当前积压待补传的离线记录条数
 * @return 待补传记录条数（未初始化时返回 0）
 */
uint16_t offline_queue_count(void);

/**
 * @brief  查询离线缓存队列是否已初始化就绪
 * @retval 1 就绪可用
 * @retval 0 未初始化
 */
uint8_t offline_queue_is_ready(void);

#endif /* SERVICES_OFFLINE_QUEUE_H */
