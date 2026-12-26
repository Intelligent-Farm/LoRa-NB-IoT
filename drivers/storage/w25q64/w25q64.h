/**
 * @file    w25q64.h
 * @brief   Winbond W25Q64FV (8 MB) SPI NOR Flash 驱动接口（严格遵循 W25Q64FV Rev L 规格书）
 */
#ifndef DRIVERS_W25Q64_H
#define DRIVERS_W25Q64_H

#include <stdint.h>

/* ==================== 芯片容量与识别常量（W25Q64FV §6.2.1） ==================== */

#define W25Q64_JEDEC_ID_SPI      0xEF4017UL /**< W25Q64FV/JV 标准 SPI JEDEC ID（EFh/40h/17h） */
#define W25Q64_JEDEC_ID_QPI      0xEF6017UL /**< W25Q64FV QPI 变体 JEDEC ID（EFh/60h/17h） */
#define W25Q64_JEDEC_ID_JVIM     0xEF7017UL /**< W25Q64JV-IM 兼容型号 JEDEC ID（EFh/70h/17h） */
#define W25Q64_JEDEC_ID_EXPECTED W25Q64_JEDEC_ID_SPI /**< 默认期望的 W25Q64 JEDEC ID */
#define W25Q64_MFR_DEV_ID_EXPECTED 0xEF16U  /**< 0x90 指令期望返回值：Winbond (EFh) + W25Q64FV (16h) */

#define W25Q64_PAGE_SIZE         256U       /**< 单次页编程最大字节数（§6.2.20） */
#define W25Q64_SECTOR_SIZE       4096U      /**< 最小擦除扇区字节数（4 KB，§6.2.22） */
#define W25Q64_TOTAL_SIZE        (8UL * 1024UL * 1024UL) /**< 总容量 8 MB（64 Mbit） */

/* ==================== 错误码 ==================== */

#define W25Q64_EOK      0U /**< 操作成功 */
#define W25Q64_ERROR    1U /**< 通信失败、芯片 ID 不匹配或 WEL 未置位 */
#define W25Q64_ETIMEOUT 2U /**< 擦除或写入忙等待超时 */
#define W25Q64_EINVAL   3U /**< 地址越界或指针参数非法 */

/* ==================== 对外接口 ==================== */

/**
 * @brief  按 W25Q64FV 规格书上电时序初始化片选与 SPI1，执行唤醒、软复位、ID 校验与写保护解除
 * @retval W25Q64_EOK      初始化成功且识别到 W25Q64 芯片
 * @retval W25Q64_ERROR    未检测到芯片或 JEDEC/Manufacturer ID 不匹配
 * @retval W25Q64_ETIMEOUT SPI 通信或芯片忙等待超时
 */
uint8_t w25q64_init(void);

/**
 * @brief  查询 W25Q64 是否已初始化并通过芯片身份自检
 * @retval 1 芯片就绪可用
 * @retval 0 未初始化或芯片异常
 */
uint8_t w25q64_is_ready(void);

/**
 * @brief  获取最近一次初始化阶段读取到的 24 位 JEDEC ID（供 OLED/日志硬件诊断）
 * @return 最近读取的 24 位 JEDEC ID（全 0xFFFFFF 通常表示 MISO 浮空或接线断开）
 */
uint32_t w25q64_get_last_jedec_id(void);

/**
 * @brief  获取最近一次初始化阶段通过 0x90 指令读取到的 16 位厂商/设备 ID（正常为 0xEF16）
 * @return 最近读取的 16 位 Manufacturer/Device ID
 */
uint16_t w25q64_get_last_mfr_dev_id(void);

/**
 * @brief  发送 0x9F 指令读取 24 位 JEDEC ID（厂商 ID + 存储器类型 + 容量编码）
 * @param[out] jedec_id 24 位 JEDEC ID 输出指针
 * @retval W25Q64_EOK      读取成功
 * @retval W25Q64_EINVAL   输出指针为空
 * @retval W25Q64_ETIMEOUT SPI 通信超时
 */
uint8_t w25q64_read_jedec_id(uint32_t *jedec_id);

/**
 * @brief  发送 0x90 指令（附带 24 位地址 0x000000）读取 16 位厂商与设备 ID
 * @param[out] mfr_dev_id 16 位 ID 输出指针（高字节为厂商 ID 0xEF，低字节为设备 ID 0x16）
 * @retval W25Q64_EOK      读取成功
 * @retval W25Q64_EINVAL   输出指针为空
 * @retval W25Q64_ETIMEOUT SPI 通信超时
 */
uint8_t w25q64_read_mfr_dev_id(uint16_t *mfr_dev_id);

/**
 * @brief  从指定地址连续读取任意长度字节数据（标准 SPI 0x03 Read Data 指令）
 * @param[in]  addr 起始字节地址（0 ~ W25Q64_TOTAL_SIZE - 1）
 * @param[out] buf  数据输出缓冲区指针
 * @param[in]  len  待读取字节数
 * @retval W25Q64_EOK      读取成功
 * @retval W25Q64_EINVAL   缓冲区为空或地址范围越界
 * @retval W25Q64_ETIMEOUT SPI 通信或芯片忙等待超时
 */
uint8_t w25q64_read(uint32_t addr, uint8_t *buf, uint32_t len);

/**
 * @brief  擦除指定地址所在的 4 KB 扇区（0x20 指令，擦除后全字节恢复为 0xFF）
 * @param[in] addr 扇区内任意字节地址（内部按 4 KB 自动对齐）
 * @retval W25Q64_EOK      擦除完成
 * @retval W25Q64_EINVAL   地址越界
 * @retval W25Q64_ERROR    写使能锁存器（WEL）置位失败
 * @retval W25Q64_ETIMEOUT 擦除等待或通信超时
 */
uint8_t w25q64_erase_sector(uint32_t addr);

/**
 * @brief  向已擦除区域连续写入数据（0x02 指令，自动按 256 字节页边界拆分页编程）
 * @param[in] addr 起始字节地址
 * @param[in] buf  待写入数据缓冲区指针
 * @param[in] len  待写入字节数
 * @retval W25Q64_EOK      写入完成
 * @retval W25Q64_EINVAL   缓冲区为空或地址范围越界
 * @retval W25Q64_ERROR    写使能锁存器（WEL）置位失败
 * @retval W25Q64_ETIMEOUT 页编程等待或通信超时
 * @note   NOR Flash 写入仅能将比特位从 1 置 0，覆写前须确保目标区域已擦除
 */
uint8_t w25q64_write(uint32_t addr, const uint8_t *buf, uint32_t len);

#endif /* DRIVERS_W25Q64_H */
