/**
 * @file    nbiot.h
 * @brief   GA7 NB-IoT 模块硬件控制、AT 事务驱动与 MQTT 接收队列接口
 */
#ifndef DRIVERS_NBIOT_H
#define DRIVERS_NBIOT_H

#include <string.h>
#include <stdio.h>
#include "nbiot_types.h"
#include "nbiot_protocol.h"
#include "nbiot_usart.h"
#include "stm32f10x.h"
#include "board_config.h"
#include "delay.h"
#include "sys.h"

/* AT响应等待超时时间（毫秒） */
#define NBIOT_AT_TIMEOUT   5000U  /* 普通命令超时 */
#define NBIOT_MQTT_TIMEOUT 15000U /* MQTT 打开/连接/订阅超时 */
#define NBIOT_LONG_TIMEOUT 50000U /* 长操作超时（网络注册等） */

/* ==================== 板级引脚映射（来源：board_gateway.h） ==================== */
#define NBIOT_PWR_GPIO_PORT           BOARD_NBIOT_PWR_GPIO_PORT
#define NBIOT_PWR_GPIO_PIN            BOARD_NBIOT_PWR_GPIO_PIN
#define NBIOT_PWR_GPIO_CLK_ENABLE()   BOARD_NBIOT_PWR_GPIO_CLK_ENABLE()

#define NBIOT_RESET_GPIO_PORT         BOARD_NBIOT_RESET_GPIO_PORT
#define NBIOT_RESET_GPIO_PIN          BOARD_NBIOT_RESET_GPIO_PIN
#define NBIOT_RESET_GPIO_CLK_ENABLE() BOARD_NBIOT_RESET_GPIO_CLK_ENABLE()

/* IO操作 */
#define NBIOT_PWR(x)                                                                                                                               \
    do {                                                                                                                                           \
        (x) ? GPIO_WriteBit(NBIOT_PWR_GPIO_PORT, NBIOT_PWR_GPIO_PIN, Bit_SET) : GPIO_WriteBit(NBIOT_PWR_GPIO_PORT, NBIOT_PWR_GPIO_PIN, Bit_RESET); \
    } while (0)

#define NBIOT_RESET(x)                                                                                                                                     \
    do {                                                                                                                                                   \
        (x) ? GPIO_WriteBit(NBIOT_RESET_GPIO_PORT, NBIOT_RESET_GPIO_PIN, Bit_SET) : GPIO_WriteBit(NBIOT_RESET_GPIO_PORT, NBIOT_RESET_GPIO_PIN, Bit_RESET); \
    } while (0)

/* ---------- 全局状态变量 ---------- */
extern volatile uint8_t g_nb_mqtt_connected; /* NB-IoT MQTT 连接状态 (1:已连接, 0:未连接) */

/* ---------- 初始化与基础操作 ---------- */

/**
 * @brief  初始化 NB-IoT 模块（硬复位、UART 初始化、AT 握手与关闭回显）
 * @param[in] baudrate UART 通信波特率
 * @retval NBIOT_EOK   初始化与握手成功
 * @retval NBIOT_ERROR 模块无响应或握手失败
 */
uint8_t nbiot_init(uint32_t baudrate);

/**
 * @brief  执行 NB-IoT 模块 AT 连通性测试（最多重试 10 次）
 * @retval NBIOT_EOK   测试成功
 * @retval NBIOT_ERROR 重试耗尽仍无正常响应
 */
uint8_t nbiot_at_test(void);

/**
 * @brief  执行单次快速 AT 探活（断网离线缓存期间避免长时间阻塞主循环）
 * @param[in] timeout_ms 单次等待 "OK" 应答的超时时间（单位：毫秒）
 * @retval NBIOT_EOK     模块已上电且正常应答 AT
 * @retval NBIOT_ERROR   模块返回错误应答
 * @retval NBIOT_TIMEOUT 超时无应答（模块断电或未连接）
 */
uint8_t nbiot_at_probe(uint32_t timeout_ms);

/**
 * @brief  配置 NB-IoT 模块指令回显开关
 * @param[in] enable 回显使能枚举（NBIOT_DISABLE / NBIOT_ENABLE）
 * @retval NBIOT_EOK    配置成功
 * @retval NBIOT_EINVAL 参数非法
 * @retval NBIOT_ERROR  模块应答失败或超时
 */
uint8_t nbiot_echo_config(nbiot_enable_t enable);

/**
 * @brief  触发 NB-IoT 模块软件复位（`AT+NRB`）
 * @retval NBIOT_EOK   复位成功
 * @retval NBIOT_ERROR 模块应答失败或超时
 */
uint8_t nbiot_sw_reset(void);

/* ---------- 网络操作 ---------- */

/**
 * @brief  检测 SIM 卡就绪状态（`AT+CPIN?`）
 * @retval NBIOT_EOK     SIM 卡已就绪
 * @retval NBIOT_ERROR   模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_check_sim(void);

/**
 * @brief  查询 NB-IoT 信号质量（`AT+CSQ`）
 * @param[out] csq 信号质量结构体输出指针
 * @retval NBIOT_EOK     查询成功
 * @retval NBIOT_EINVAL  输出指针为空
 * @retval NBIOT_ERROR   模块返回错误或格式异常
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_get_csq(nbiot_csq_t *csq);

/**
 * @brief  查询 NB-IoT 网络注册状态（`AT+CREG?`）
 * @param[out] stat 网络注册状态输出指针
 * @retval NBIOT_EOK     查询成功
 * @retval NBIOT_EINVAL  输出指针为空
 * @retval NBIOT_ERROR   模块返回错误或格式异常
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_get_creg(nbiot_creg_stat_t *stat);

/**
 * @brief  发起蜂窝网络附着请求（`AT+CGATT=1`）
 * @retval NBIOT_EOK     命令执行成功
 * @retval NBIOT_ERROR   模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_attach_network(void);

/**
 * @brief  查询 NB-IoT 当前是否已完成网络附着（`AT+CGATT?`）
 * @retval NBIOT_EOK     已附着网络
 * @retval NBIOT_ERROR   未附着或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_is_attached(void);

/**
 * @brief  发起网络附着并轮询等待直到附着成功或超时
 * @param[in] timeout_ms 最长等待时长（单位：毫秒）
 * @retval NBIOT_EOK     附着成功
 * @retval NBIOT_ERROR   附着指令发送失败
 * @retval NBIOT_TIMEOUT 超时仍未附着成功
 */
uint8_t nbiot_wait_attached(uint32_t timeout_ms);

/**
 * @brief  关闭 GA7 模组 PSM / eDRX / PMU 睡眠模式，保证无上行期间云端下行指令随时可达
 * @retval NBIOT_EOK   全部休眠禁用指令均应答 OK
 * @retval NBIOT_ERROR 至少一条指令失败或超时（不阻断后续业务）
 */
uint8_t nbiot_disable_sleep(void);

/* ---------- MQTT 操作 ---------- */

/**
 * @brief  配置指定 MQTT socket 的保活心跳周期（`AT+ECMTCFG="keepalive"`）
 * @param[in] socket_id   MQTT 客户端 socket 编号
 * @param[in] keepalive_s 心跳保活周期（秒，范围 0 ~ 3600）
 * @retval NBIOT_EOK     配置成功
 * @retval NBIOT_EINVAL  参数非法
 * @retval NBIOT_ERROR   模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_set_keepalive(uint8_t socket_id, uint16_t keepalive_s);

/**
 * @brief  打开 NB-IoT MQTT TCP 网络连接
 * @param[in] socket_id MQTT 客户端 socket 编号
 * @param[in] host      Broker 主机名或 IP 地址
 * @param[in] port      Broker 端口号
 * @retval NBIOT_EOK     TCP 连接打开成功
 * @retval NBIOT_EINVAL  参数非法或命令超长
 * @retval NBIOT_ERROR   打开失败或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_open(uint8_t socket_id, const char *host, uint16_t port);

/**
 * @brief  发起 MQTT 客户端登录认证（成功后置位 g_nb_mqtt_connected）
 * @param[in] socket_id MQTT 客户端 socket 编号
 * @param[in] clientid  客户端 ID
 * @param[in] username  认证用户名
 * @param[in] password  认证密码
 * @retval NBIOT_EOK     登录成功
 * @retval NBIOT_EINVAL  参数非法或命令超长
 * @retval NBIOT_ERROR   登录被拒绝或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_connect(uint8_t socket_id, const char *clientid,
                           const char *username, const char *password);

/**
 * @brief  订阅指定 MQTT 主题
 * @param[in] socket_id MQTT 客户端 socket 编号
 * @param[in] msgid     订阅消息 ID
 * @param[in] topic     待订阅主题名
 * @param[in] qos       期望 QoS 等级（0 ~ 2）
 * @retval NBIOT_EOK     订阅成功且协商 QoS 合法
 * @retval NBIOT_EINVAL  参数非法或命令超长
 * @retval NBIOT_ERROR   订阅被拒绝或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                             const char *topic, uint8_t qos);

/**
 * @brief  发布 MQTT 文本负载消息
 * @param[in] socket_id MQTT 客户端 socket 编号
 * @param[in] msgid     发布消息 ID
 * @param[in] qos       发布 QoS 等级（0 ~ 2）
 * @param[in] retain    保留消息标志（0 或 1）
 * @param[in] topic     目标主题名
 * @param[in] payload   文本负载内容
 * @retval NBIOT_EOK     发布成功
 * @retval NBIOT_EINVAL  参数非法或命令超长
 * @retval NBIOT_ERROR   发布失败或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                           uint8_t qos, uint8_t retain,
                           const char *topic, const char *payload);

/**
 * @brief  发布 MQTT 十六进制负载消息（负载不加双引号）
 * @param[in] socket_id   MQTT 客户端 socket 编号
 * @param[in] msgid       发布消息 ID
 * @param[in] qos         发布 QoS 等级（0 ~ 2）
 * @param[in] retain      保留消息标志（0 或 1）
 * @param[in] topic       目标主题名
 * @param[in] payload_hex 十六进制负载字符串
 * @retval NBIOT_EOK     发布成功
 * @retval NBIOT_EINVAL  参数非法或命令超长
 * @retval NBIOT_ERROR   发布失败或模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                               uint8_t qos, uint8_t retain,
                               const char *topic, const char *payload_hex);

/**
 * @brief  关闭指定 MQTT 客户端连接并清除连接状态标志
 * @param[in] socket_id MQTT 客户端 socket 编号
 * @retval NBIOT_EOK     关闭成功
 * @retval NBIOT_EINVAL  参数非法
 * @retval NBIOT_ERROR   模块返回错误
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_mqtt_close(uint8_t socket_id);

/* ---------- 消息接收（轮询） ---------- */

/**
 * @brief  非阻塞提取一条已缓存或刚到达的 MQTT 异步下行消息
 * @param[out] recv 接收消息结构体输出指针
 * @retval NBIOT_EOK    成功提取一条消息
 * @retval NBIOT_EBUSY  当前暂无新消息
 * @retval NBIOT_ERROR  帧解析异常或队列溢出
 * @retval NBIOT_EINVAL 输出指针为空
 */
uint8_t nbiot_mqtt_recv(nbiot_mqtt_recv_t *recv);

/* ---------- 工具函数（兼容保留，转发至 nbiot_protocol） ---------- */

/**
 * @brief  转义 JSON 字符串中的双引号与反斜杠（兼容接口，转发至 nbiot_proto_escape_json）
 * @param[out] dst     输出缓冲区
 * @param[in]  dst_len 输出缓冲区总容量（字节，含末尾 `\0`）
 * @param[in]  src     原始字符串
 * @return 转义后的长度（`>= 0`）；参数非法或缓冲区不足时返回 -1
 */
int escape_json_for_at(char *dst, size_t dst_len, const char *src);

/* ---------- 时间获取 ---------- */

/**
 * @brief  通过 `AT+CCLK?` 获取蜂窝网络时间并转换为 Unix 时间戳
 * @param[out] timestamp Unix 时间戳输出指针（单位：秒）
 * @retval NBIOT_EOK     获取并换算成功
 * @retval NBIOT_EINVAL  输出指针为空
 * @retval NBIOT_ERROR   模块返回错误或时间格式非法
 * @retval NBIOT_TIMEOUT 等待应答超时
 */
uint8_t nbiot_get_timestamp(uint32_t *timestamp);

#endif /* DRIVERS_NBIOT_H */
