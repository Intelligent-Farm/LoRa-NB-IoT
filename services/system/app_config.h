/**
 * @file    app_config.h
 * @brief   全局业务与通信参数集中配置（调度周期、LoRa 射频参数、NB-IoT MQTT 参数）
 * @note    修改云端地址、LoRa 信道或采集频率时，统一在本文件调整，无需改动驱动源码。
 */
#ifndef SERVICES_APP_CONFIG_H
#define SERVICES_APP_CONFIG_H

/* ==================== 系统可靠性与硬件容错参数 ==================== */

#define APP_IWDG_TIMEOUT_MS    12000U /**< 独立看门狗超时时间（毫秒） */
#define APP_I2C_TIMEOUT_MS     20U    /**< 硬件 I2C 单步状态等待超时（毫秒） */
#define APP_SPI_TIMEOUT_MS     20U    /**< 硬件 SPI 单字节收发等待超时（毫秒） */
#define APP_SENSOR_RETRY_COUNT 2U     /**< 单路传感器偶发失败最大重试次数 */

/* ==================== 网关 W25Q64 断网离线缓存参数 ==================== */

#define APP_OFFLINE_CACHE_BASE_ADDR     0x000000UL /**< Flash 离线队列起始地址（4KB 对齐） */
#define APP_EDGE_RULES_FLASH_ADDR       0x010000UL /**< 断网边缘联动规则专用 Flash 扇区起始地址（4KB 对齐，不与离线队列冲突） */
#define APP_OFFLINE_CACHE_SECTOR_COUNT  16U        /**< 离线队列占用扇区数（16 × 4KB = 64KB，最多缓存 1024 条） */
#define APP_OFFLINE_FLUSH_INTERVAL_MS   1500U      /**< 复网后历史缓存节流补传间隔（毫秒） */

/* ==================== 采集节点调度周期（毫秒） ==================== */

#define APP_NODE_COLLECT_INTERVAL_MS 1000U /**< 传感器采集周期：1 秒 */
#define APP_NODE_SEND_INTERVAL_MS    3000U /**< LoRa 数据上报周期：3 秒（网关收到后立即上传云端） */

/* ==================== LoRa（亿佰特 E22-T）通信与三节点定点参数 ==================== */

#define APP_LORA_UART_BAUDRATE 115200U                 /**< 传输模式（模式 0）串口波特率 */
#define APP_LORA_NETID         0U                      /**< 公共网络码（三节点保持一致） */
#define APP_LORA_CHANNEL       23U                     /**< 通信信道 23（433.125 MHz） */
#define APP_LORA_ADDR_GATEWAY  0x0001U                 /**< 网关端模块地址 */
#define APP_LORA_ADDR_NODE     0x0002U                 /**< 采集节点模块地址 */
#define APP_LORA_ADDR_ACTUATOR 0x0003U                 /**< 执行器节点模块地址 */

#if defined(DEVICE_GATEWAY)
#define APP_LORA_LOCAL_ADDR APP_LORA_ADDR_GATEWAY
#elif defined(DEVICE_NODE)
#define APP_LORA_LOCAL_ADDR APP_LORA_ADDR_NODE
#elif defined(DEVICE_ACTUATOR)
#define APP_LORA_LOCAL_ADDR APP_LORA_ADDR_ACTUATOR
#else
#define APP_LORA_LOCAL_ADDR APP_LORA_ADDR_NODE
#endif

#define APP_LORA_WLRATE     LORA_WLRATE_19K2        /**< 空中速率 19.2 kbps */
#define APP_LORA_TPOWER     LORA_TPOWER_LOW         /**< 低功率档位（T22 为 10 dBm / ~30 mA，3.3V 供电稳健且避免近距饱和） */
#define APP_LORA_TMODE      LORA_TMODE_DT           /**< 定点传输模式（地址+信道定向直达） */
#define APP_LORA_PACKET_LEN LORA_PACKET_240B        /**< 单包分包上限 240 字节 */
#define APP_LORA_LBT        LORA_DISABLE            /**< 关闭 LBT 避免近距离部署触发 2 秒退避延迟（定点模式 + 1.2s 重传保底） */
#define APP_LORA_DRSSI      LORA_DISABLE            /**< 关闭数据尾随 RSSI 字节，保持纯 JSON 帧 */
#define APP_LORA_ROUTER     LORA_DISABLE            /**< 关闭中继转发 */
#define APP_LORA_UARTRATE   LORA_UARTRATE_115200BPS /**< 传输模式串口波特率 115200 */
#define APP_LORA_UARTPARI   LORA_UARTPARI_NONE      /**< 无校验 8N1 */

/* ==================== NB-IoT 与 MQTT 云端参数 ==================== */

#define APP_NBIOT_UART_BAUDRATE         115200U
#define APP_NBIOT_MQTT_SOCKET_ID        0U
#define APP_NBIOT_MQTT_HOST             "122.51.36.76"
#define APP_NBIOT_MQTT_PORT             1883U
#define APP_NBIOT_MQTT_CLIENT_ID        "myClient123"
#define APP_NBIOT_MQTT_USERNAME         "user1"
#define APP_NBIOT_MQTT_PASSWORD         "pass123"
#define APP_NBIOT_MQTT_KEEPALIVE_S      30U    /**< MQTT 心跳保活周期（秒，缩短至 30s 防止无上行时蜂窝下行进入休眠） */

#define APP_NBIOT_TOPIC_SENSOR          "farm/sensor/collect"
#define APP_NBIOT_TOPIC_CONTROL         "farm/control/set"
#define APP_NBIOT_TOPIC_CONTROL_ACK     "farm/control/ack"
#define APP_NBIOT_TOPIC_RULES           "farm/control/rules"

#define APP_NBIOT_ATTACH_TIMEOUT_MS     20000U /* 开机附着网络最大等待时间 */
#define APP_NBIOT_RECONNECT_INTERVAL_MS 15000U /* 断线自动重连冷却周期 */
#define APP_NBIOT_SEND_FAIL_THRESHOLD   3U     /* 连续发布失败触发重连的阈值 */
#define APP_NBIOT_CSQ_QUERY_INTERVAL_MS 30000U /* 信号质量 CSQ 节流查询周期（减少 NB-IoT 串口阻塞） */

#endif /* SERVICES_APP_CONFIG_H */
