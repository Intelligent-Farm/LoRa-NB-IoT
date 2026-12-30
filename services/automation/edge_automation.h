/**
 * @file    edge_automation.h
 * @brief   网关端断网边缘本地联动引擎与外部 Flash 规则持久化接口
 * @note    纯 C99 实现，通过 offline_flash_ops_t 注入 Flash 读写擦操作，支持宿主机全模拟单测。
 *          仅在 NB-IoT 离线且云端模式为自动（auto）时接管控制；联网期间由云端主导，避免双端抢控。
 */
#ifndef SERVICES_EDGE_AUTOMATION_H
#define SERVICES_EDGE_AUTOMATION_H

#include <stddef.h>
#include <stdint.h>
#include "control_data.h"
#include "offline_queue.h"
#include "sensor_data.h"

/* ==================== 常量与返回码 ==================== */

#define EDGE_MAX_RULES          8U    /**< 网关本地最多持久化的启用联动规则条数 */
#define EDGE_RULES_JSON_MAX_LEN 255U  /**< MQTT 规则同步精简 JSON 最大长度（字节） */
#define EDGE_MANUAL_HOLD_MS     60000UL /**< 执行端现场手动翻转后的边缘联动保护退避时间（毫秒） */

#define EDGE_EOK    0U /**< 操作成功 */
#define EDGE_EINVAL 1U /**< 参数非法或规则格式无效 */
#define EDGE_EIO    2U /**< Flash 持久化读/写/擦失败 */

/* ==================== 规则数据类型定义 ==================== */

/**
 * @brief  边缘联动监测指标编码（与上位机 MQTT 同步协议一致）
 */
typedef enum {
    EDGE_METRIC_TEMP      = 0, /**< 空气温度（℃ × 10） */
    EDGE_METRIC_AIR_HUMI  = 1, /**< 空气湿度（%RH × 10） */
    EDGE_METRIC_SOIL_HUMI = 2, /**< 土壤湿度（% × 10） */
    EDGE_METRIC_LIGHT     = 3, /**< 光照强度（lux × 10） */
    EDGE_METRIC_PH        = 4, /**< 土壤 pH（pH × 10） */
    EDGE_METRIC_CO2       = 5  /**< CO2 浓度（ppm × 10） */
} edge_metric_t;

/**
 * @brief  边缘联动回差触发方向枚举
 */
typedef enum {
    EDGE_DIR_BELOW = 0, /**< 低开高关：<= trigger 开，>= release 关（trigger < release） */
    EDGE_DIR_ABOVE = 1  /**< 高开低关：>= trigger 开，<= release 关（trigger > release） */
} edge_direction_t;

/**
 * @brief  单条边缘回差联动规则结构体（阈值采用 0.1 精度定点整数存储）
 */
typedef struct
{
    uint8_t metric;         /**< 监测指标（edge_metric_t，0~5） */
    uint8_t device;         /**< 目标执行器（control_device_t，1~5） */
    uint8_t direction;      /**< 触发方向（edge_direction_t，0~1） */
    uint8_t reserved;       /**< 对齐保留字节（置 0） */
    int32_t trigger_x10;    /**< 开启阈值 × 10 */
    int32_t release_x10;    /**< 关闭阈值 × 10 */
    uint16_t cooldown_sec;  /**< 同一规则触发冷却防抖时间（秒，0~3600） */
    uint16_t reserved2;     /**< 对齐保留字节（置 0） */
} edge_rule_t;

/**
 * @brief  边缘联动规则集快照结构体
 */
typedef struct
{
    uint8_t cloud_mode;                 /**< 云端同步的控制模式（0：manual，1：auto） */
    uint8_t rule_count;                 /**< 有效启用规则条数（0 ~ EDGE_MAX_RULES） */
    edge_rule_t rules[EDGE_MAX_RULES];  /**< 规则数组 */
} edge_ruleset_t;

/* ==================== 对外接口 ==================== */

/**
 * @brief  初始化边缘联动引擎，并尝试从外部 NOR Flash 恢复上次掉电前同步的规则集
 * @param[in] ops        底层 Flash 读写擦回调表指针（可为 NULL，表示仅内存运行不落盘）
 * @param[in] flash_addr 规则专用 4 KB 扇区起始地址（须 4 KB 对齐）
 * @retval EDGE_EOK    初始化完成（无论 Flash 是否有历史规则均正常进入就绪态）
 * @retval EDGE_EINVAL 地址未按 4 KB 对齐
 */
uint8_t edge_automation_init(const offline_flash_ops_t *ops, uint32_t flash_addr);

/**
 * @brief  严格解析云端下发的精简规则同步 JSON（格式：{"m":1,"r":[[metric,dev,dir,trig_x10,rel_x10,cool_s],...]}）
 * @param[in]  json    JSON 文本指针
 * @param[in]  len     JSON 字节长度
 * @param[out] out_set 解析后的规则集输出指针
 * @retval 1 解析且业务合法性校验通过
 * @retval 0 格式错误、越界或回差方向不合法
 */
uint8_t edge_automation_parse_json(const char *json, size_t len, edge_ruleset_t *out_set);

/**
 * @brief  更新内存中的联动规则集，并在内容变更且 Flash 可用时持久化落盘
 * @param[in] set 新的有效规则集指针
 * @retval EDGE_EOK    更新成功（内容未变时自动跳过擦写以保护 Flash 寿命）
 * @retval EDGE_EINVAL 指针为空或规则参数非法
 * @retval EDGE_EIO    内存已更新但 Flash 擦写失败
 */
uint8_t edge_automation_apply_and_save(const edge_ruleset_t *set);

/**
 * @brief  通知边缘引擎某执行器通道的最新确认状态（用于防重复下发与现场手动接管退避）
 * @param[in] device             目标执行器枚举
 * @param[in] state              最新确认开关状态
 * @param[in] is_manual_override 是否为执行端现场手动操作（1：开启退避保护窗口，0：普通回执）
 * @param[in] now_ms             当前系统毫秒时间戳
 */
void edge_automation_notify_device_state(control_device_t device,
                                         control_state_t state,
                                         uint8_t is_manual_override,
                                         uint32_t now_ms);

/**
 * @brief  清除某执行器通道的乐观缓存状态（在 LoRa 入队/发送失败或重传耗尽超时未获 ACK 时回滚）
 * @param[in] device 目标执行器枚举
 */
void edge_automation_invalidate_device_state(control_device_t device);

/**
 * @brief  根据最新传感器数据包评估断网边缘联动规则并产出待下发的控制指令列表
 * @param[in]  data      采集节点上报的传感器数据包指针
 * @param[in]  nb_online 当前 NB-IoT 在线状态（1：在线由云端接管，0：离线启用边缘自治）
 * @param[in]  now_ms    当前系统毫秒时间戳
 * @param[out] out_cmds  生成的控制指令输出数组
 * @param[in]  max_cmds  输出数组最大容量
 * @return 本次评估实际生成的待下发控制指令条数（0 ~ max_cmds）
 */
uint8_t edge_automation_evaluate(const sensor_data_t *data,
                                 uint8_t nb_online,
                                 uint32_t now_ms,
                                 control_cmd_t *out_cmds,
                                 uint8_t max_cmds);

/**
 * @brief  查询边缘本地联动当前是否处于激活接管态（离线 + 自动模式 + 至少 1 条规则）
 * @param[in] nb_online 当前 NB-IoT 在线状态（1：在线，0：离线）
 * @retval 1 边缘自治激活中
 * @retval 0 待机或手动模式
 */
uint8_t edge_automation_is_active(uint8_t nb_online);

/**
 * @brief  查询当前已加载的有效联动规则条数
 * @return 规则条数（0 ~ EDGE_MAX_RULES）
 */
uint8_t edge_automation_get_rule_count(void);

/**
 * @brief  查询当前缓存的云端同步控制模式
 * @retval 1 自动模式（auto）
 * @retval 0 手动模式（manual）
 */
uint8_t edge_automation_get_mode(void);

/**
 * @brief  读取当前缓存的边缘联动规则集只读快照（供 OLED 规则页渲染使用）
 * @param[out] out_set 规则集快照输出指针
 */
void edge_automation_get_ruleset(edge_ruleset_t *out_set);

/**
 * @brief  查询当前规则集变更版本号（每次从 Flash 恢复或云端同步导致规则/模式变更时递增）
 * @return 单调递增的 32 位版本号
 */
uint32_t edge_automation_get_revision(void);

#endif /* SERVICES_EDGE_AUTOMATION_H */
