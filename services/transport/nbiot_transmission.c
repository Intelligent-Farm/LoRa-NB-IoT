/**
 * @file    nbiot_transmission.c
 * @brief   NB-IoT 传输适配层实现（MQTT 入网、重连维护、传感发布与控制接收）
 */
#include "nbiot_transmission.h"
#include "iwdg.h"

#define NBIOT_MQTT_SOCKET_ID APP_NBIOT_MQTT_SOCKET_ID
#define NBIOT_MQTT_HOST APP_NBIOT_MQTT_HOST
#define NBIOT_MQTT_PORT APP_NBIOT_MQTT_PORT
#define NBIOT_MQTT_CLIENT_ID APP_NBIOT_MQTT_CLIENT_ID
#define NBIOT_MQTT_USERNAME APP_NBIOT_MQTT_USERNAME
#define NBIOT_MQTT_PASSWORD APP_NBIOT_MQTT_PASSWORD
#define NBIOT_ATTACH_TIMEOUT_MS APP_NBIOT_ATTACH_TIMEOUT_MS
#define NBIOT_RECONNECT_INTERVAL_MS APP_NBIOT_RECONNECT_INTERVAL_MS
#define NBIOT_SEND_FAIL_THRESHOLD APP_NBIOT_SEND_FAIL_THRESHOLD
#define NBIOT_AT_PROBE_TIMEOUT_MS 300U /**< 断线重连前单次快速 AT 探活超时（毫秒） */
#define NBIOT_PROBE_RESET_THRESHOLD 4U /**< 连续 AT 探活无响应达到此次数时执行一次硬复位自愈 */

static uint8_t s_send_fail_count = 0;
static uint8_t s_fast_reconn_fails = 0;
static uint8_t s_probe_fail_count = 0;
static uint32_t s_last_reconn_ms = 0;
static uint8_t s_reconn_attempted = 0;
static uint16_t s_mqtt_msgid = 1U;

static uint8_t nbiot_startup(uint32_t baudrate);
static uint8_t nbiot_mqtt_reconnect_fast(void);

/**
 * @brief  分配下一个非零 MQTT 发布消息 ID（1 ~ 65535 循环递增）
 * @return 分配的 16 位消息 ID
 */
static uint16_t nbiot_next_mqtt_msgid(void)
{
    uint16_t id = s_mqtt_msgid;
    s_mqtt_msgid++;
    if (s_mqtt_msgid == 0U)
    {
        s_mqtt_msgid = 1U;
    }
    return id;
}

/**
 * @brief  将底层 NB-IoT 发布返回码映射为传输层状态码并更新连续失败计数
 * @param[in] nb_ret 底层 nbiot_mqtt_publish 返回码
 * @retval TRANS_OK    发布成功（清零失败计数）
 * @retval TRANS_BUSY  发布超时（累加失败计数）
 * @retval TRANS_ERROR 发布错误（累加失败计数）
 */
static uint8_t nbiot_map_publish_result(uint8_t nb_ret)
{
    switch (nb_ret)
    {
    case NBIOT_EOK:
        s_send_fail_count = 0;
        s_fast_reconn_fails = 0;
        return TRANS_OK;
    case NBIOT_TIMEOUT:
        if (s_send_fail_count < NBIOT_SEND_FAIL_THRESHOLD)
        {
            s_send_fail_count++;
        }
        /* 若超时后快速 AT 探活也无响应，说明模块已断电/失联，立刻转入离线态避免后续帧继续阻塞 5s */
        if (nbiot_at_probe(NBIOT_AT_PROBE_TIMEOUT_MS) != NBIOT_EOK ||
            s_send_fail_count >= NBIOT_SEND_FAIL_THRESHOLD)
        {
            g_nb_mqtt_connected = 0U;
            s_last_reconn_ms = get_ms();
            s_reconn_attempted = 1U;
        }
        return TRANS_BUSY;
    default:
        if (s_send_fail_count < NBIOT_SEND_FAIL_THRESHOLD)
        {
            s_send_fail_count++;
        }
        if (s_send_fail_count >= NBIOT_SEND_FAIL_THRESHOLD)
        {
            g_nb_mqtt_connected = 0U;
        }
        return TRANS_ERROR;
    }
}

uint8_t transmission_nbiot_init(void)
{
    uint8_t ret = nbiot_startup(APP_NBIOT_UART_BAUDRATE);
    oled_clear(&oled);
    s_last_reconn_ms = get_ms();
    s_reconn_attempted = 1;
    if (ret == NBIOT_EOK)
    {
        s_send_fail_count = 0;
        s_fast_reconn_fails = 0;
        return TRANS_OK;
    }
    g_nb_mqtt_connected = 0;
    return TRANS_ERROR;
}

uint8_t transmission_nbiot_maintain(void)
{
    uint32_t now = get_ms();
    uint8_t ret;

    if (g_nb_mqtt_connected && s_send_fail_count < NBIOT_SEND_FAIL_THRESHOLD)
    {
        return TRANS_NO_DATA;
    }

    if (s_reconn_attempted && (now - s_last_reconn_ms < NBIOT_RECONNECT_INTERVAL_MS))
    {
        return TRANS_BUSY;
    }

    /* 先用 300ms 快速探活确认模块已上电有应答，避免模块断电时每轮阻塞 20~50 秒；
     * 若连续探活失败达到阈值，则执行一次硬复位自愈以唤醒假死模组 */
    if (nbiot_at_probe(NBIOT_AT_PROBE_TIMEOUT_MS) != NBIOT_EOK)
    {
        s_probe_fail_count++;
        if (s_probe_fail_count < NBIOT_PROBE_RESET_THRESHOLD)
        {
            g_nb_mqtt_connected = 0U;
            s_last_reconn_ms = get_ms();
            s_reconn_attempted = 1U;
            return TRANS_ERROR;
        }
        s_probe_fail_count = 0U;
        s_fast_reconn_fails = 2U; /* 强制走完整硬复位流程 */
    }
    else
    {
        s_probe_fail_count = 0U;
    }

    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT);
    oled_set_cursor(&oled, 12, 36);
    oled_draw_string(&oled, "NB Reconn...");
    oled_send_buffer(&oled);

    if (s_fast_reconn_fails < 2)
    {
        ret = nbiot_mqtt_reconnect_fast();
        if (ret != NBIOT_EOK)
        {
            s_fast_reconn_fails++;
        }
    }
    else
    {
        /* 快速重连连续失败 2 次后，执行完整硬复位 + 重新附着 */
        s_fast_reconn_fails = 0;
        ret = nbiot_startup(APP_NBIOT_UART_BAUDRATE);
    }

    /* 在重连流程结束后再记冷却起点，保证每次失败之间留足完整冷却窗口供 LoRa 离线缓存 */
    s_last_reconn_ms = get_ms();
    s_reconn_attempted = 1U;

    oled_clear(&oled);
    oled_send_buffer(&oled);

    if (ret == NBIOT_EOK)
    {
        s_send_fail_count = 0;
        s_fast_reconn_fails = 0;
        return TRANS_OK;
    }

    g_nb_mqtt_connected = 0;
    return TRANS_ERROR;
}

uint8_t transmission_nbiot_send(const sensor_data_t *data)
{
    char json_buf[256];
    int len;
    uint8_t nb_ret;

    if (data == NULL || !data->data_valid)
    {
        return TRANS_NO_DATA;
    }

    /* 已确认断链时直接返回失败，避免无意义阻塞 5s 等待 AT 超时 */
    if (!g_nb_mqtt_connected)
    {
        if (s_send_fail_count < NBIOT_SEND_FAIL_THRESHOLD)
        {
            s_send_fail_count++;
        }
        return TRANS_ERROR;
    }

    len = pack_json(data, json_buf, sizeof(json_buf));
    if (len == -1)
    {
        return TRANS_ERROR;
    }

    nb_ret = nbiot_mqtt_publish(NBIOT_MQTT_SOCKET_ID, nbiot_next_mqtt_msgid(), 1, 0,
                                APP_NBIOT_TOPIC_SENSOR, json_buf);
    return nbiot_map_publish_result(nb_ret);
}

uint8_t transmission_nbiot_send_control_ack(const control_ack_t *ack)
{
    char json_buf[CONTROL_ACK_JSON_MAX_LEN + 1U];
    uint8_t nb_ret;

    if (ack == NULL)
    {
        return TRANS_ERROR;
    }
    if (!g_nb_mqtt_connected)
    {
        if (s_send_fail_count < NBIOT_SEND_FAIL_THRESHOLD)
        {
            s_send_fail_count++;
        }
        return TRANS_ERROR;
    }
    if (control_ack_pack(ack, json_buf, sizeof(json_buf)) < 0)
    {
        return TRANS_ERROR;
    }

    nb_ret = nbiot_mqtt_publish(NBIOT_MQTT_SOCKET_ID, nbiot_next_mqtt_msgid(), 1, 0,
                                CONTROL_ACK_MQTT_TOPIC, json_buf);
    return nbiot_map_publish_result(nb_ret);
}

nbiot_status_t transmission_nbiot_get_status(void)
{
    nbiot_status_t status;
    static int8_t cached_rssi = -1;
    static uint32_t last_csq_time = 0;
    static uint8_t first_call = 1;
    uint32_t now = get_ms();

    status.connected = g_nb_mqtt_connected;

    /* 断网离线态下跳过阻塞式 AT+CSQ 轮询，保证 LoRa 接收与 W25Q64 落盘零阻塞 */
    if (!g_nb_mqtt_connected)
    {
        cached_rssi = -1;
        first_call = 1;
        status.csq = -1;
        return status;
    }

    status.csq = cached_rssi;

    /* 首次在线或超过节流间隔（app_config.h 配置）时查询一次 CSQ */
    if (first_call || (now - last_csq_time >= APP_NBIOT_CSQ_QUERY_INTERVAL_MS))
    {
        first_call = 0;

        nbiot_csq_t csq;
        if (nbiot_get_csq(&csq) == NBIOT_EOK)
        {
            cached_rssi = csq.rssi;
        }
        else
        {
            cached_rssi = -1;
        }
        last_csq_time = now;
        status.csq = cached_rssi;
    }
    return status;
}

/**
 * @brief  不重启模块直接快速重建 MQTT TCP 会话并重新订阅控制主题
 * @retval NBIOT_EOK     重连与订阅成功
 * @retval NBIOT_EINVAL  MQTT 配置参数非法
 * @retval NBIOT_ERROR   附着、建连或订阅失败
 * @retval NBIOT_TIMEOUT 操作超时
 */
static uint8_t nbiot_mqtt_reconnect_fast(void)
{
    uint8_t ret;

    /* 0. 模块若刚重新上电，关闭回显并禁用 PSM/eDRX/PMU 睡眠确保下行随时可达 */
    (void)nbiot_echo_config(NBIOT_DISABLE);
    (void)nbiot_disable_sleep();

    /* 1. 尝试关闭残留 socket（即使已关闭也继续） */
    nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
    g_nb_mqtt_connected = 0;

    /* 2. 确认网络仍处于附着状态，若已掉附着则重新等待附着 */
    if (nbiot_is_attached() != NBIOT_EOK)
    {
        ret = nbiot_wait_attached(15000U);
        if (ret != NBIOT_EOK)
            return ret;
        iwdg_feed();
        delay_ms(1000);
        iwdg_feed();
    }

    /* 3. 配置短 MQTT 心跳保活，重新建立 TCP/MQTT 会话并订阅控制主题 */
    (void)nbiot_mqtt_set_keepalive(NBIOT_MQTT_SOCKET_ID, APP_NBIOT_MQTT_KEEPALIVE_S);
    ret = nbiot_mqtt_open(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_HOST, NBIOT_MQTT_PORT);
    if (ret != NBIOT_EOK)
        return ret;

    ret = nbiot_mqtt_connect(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_CLIENT_ID,
                             NBIOT_MQTT_USERNAME, NBIOT_MQTT_PASSWORD);
    if (ret != NBIOT_EOK)
        return ret;

    ret = nbiot_mqtt_subscribe(NBIOT_MQTT_SOCKET_ID, 1, CONTROL_MQTT_TOPIC, 1);
    if (ret != NBIOT_EOK)
    {
        nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
        g_nb_mqtt_connected = 0;
        return ret;
    }

    /* 同步订阅边缘联动规则保留主题（即使失败也不阻断主控制链路） */
    (void)nbiot_mqtt_subscribe(NBIOT_MQTT_SOCKET_ID, 2, RULES_MQTT_TOPIC, 1);

    return NBIOT_EOK;
}

/**
 * @brief  执行 NB-IoT 完整开机流程（OLED 提示、硬复位初始化、网络附着、MQTT 登录与订阅）
 * @param[in] baudrate NB-IoT 串口通信波特率
 * @retval NBIOT_EOK     启动并完成 MQTT 订阅
 * @retval NBIOT_EINVAL  MQTT 配置参数非法
 * @retval NBIOT_ERROR   某阶段执行失败
 * @retval NBIOT_TIMEOUT 附着或连接超时
 */
static uint8_t nbiot_startup(uint32_t baudrate)
{
    uint8_t ret;
    nbiot_csq_t csq = {-1, -1};

    g_nb_mqtt_connected = 0;

    /* 显示标题 */
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);      /* 设置白画笔 */
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT); /* 透明画刷 */
    oled_set_cursor(&oled, 0, 25);
    oled_draw_string(&oled, "*******************");
    oled_set_cursor(&oled, 0, 40);
    oled_draw_string(&oled, "<<<   NB-IoT   >>>");
    oled_set_cursor(&oled, 0, 55);
    oled_draw_string(&oled, "*******************");
    oled_send_buffer(&oled); // 立即显示
    delay_ms(500);           // 保留必要延时

    // 1. 模块硬件初始化 + AT 测试 + 关闭回显
    ret = nbiot_init(baudrate);
    if (ret != NBIOT_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 40);
        oled_draw_string(&oled, "NB err!");
        oled_send_buffer(&oled);
        return ret;
    }
    oled_clear(&oled); // 清屏，准备显示进度
    oled_set_cursor(&oled, 30, 40);
    oled_draw_string(&oled, "NB OK!");
    oled_send_buffer(&oled); // 立即刷新

    /* 在网络附着前关闭 PSM/eDRX/PMU 睡眠，使附着协商直接生效，防止无上行时下行指令阻塞 */
    (void)nbiot_disable_sleep();
    iwdg_feed();

    // 2. 附着网络并轮询 AT+CGATT? 确认附着完成（最长 20 秒）
    ret = nbiot_wait_attached(NBIOT_ATTACH_TIMEOUT_MS);
    if (ret != NBIOT_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 16, 40);
        oled_draw_string(&oled, "Attach fail!");
        oled_send_buffer(&oled);
        return ret;
    }
    oled_clear(&oled);
    oled_set_cursor(&oled, 0, 12);
    oled_draw_string(&oled, "Attached");
    oled_send_buffer(&oled);

    // 3. 查询信号质量
    nbiot_get_csq(&csq);
    oled_set_cursor(&oled, 0, 24);
    oled_printf(&oled, "CSQ:%d,%d", csq.rssi, csq.ber);
    oled_send_buffer(&oled);

    /* 刚附着完成时给 PDP/IP 数据承载留出稳定时间，并清理可能残留的旧 socket */
    iwdg_feed();
    delay_ms(1500);
    iwdg_feed();
    nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);

    /* 配置短 MQTT 保活心跳（30s），即使采集节点离线也能维持蜂窝下行通路活跃 */
    (void)nbiot_mqtt_set_keepalive(NBIOT_MQTT_SOCKET_ID, APP_NBIOT_MQTT_KEEPALIVE_S);

    // 4. 打开 MQTT 连接（socket），若首次因网络刚就绪或旧会话未清失败则自动重试一次
    ret = nbiot_mqtt_open(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_HOST, NBIOT_MQTT_PORT);
    if (ret != NBIOT_EOK)
    {
        nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
        delay_ms(1000);
        ret = nbiot_mqtt_open(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_HOST, NBIOT_MQTT_PORT);
    }
    if (ret != NBIOT_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 10, 20);
        oled_draw_string(&oled, "MQTT open fail");
        oled_send_buffer(&oled);
        return ret;
    }
    oled_set_cursor(&oled, 0, 36);
    oled_draw_string(&oled, "MQTT open OK");
    oled_send_buffer(&oled);

    // 5. MQTT 连接（若首次连接被旧会话阻塞或超时，关闭重开后自动重试一次）
    ret = nbiot_mqtt_connect(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_CLIENT_ID,
                             NBIOT_MQTT_USERNAME, NBIOT_MQTT_PASSWORD);
    if (ret != NBIOT_EOK)
    {
        nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
        delay_ms(1000);
        if (nbiot_mqtt_open(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_HOST, NBIOT_MQTT_PORT) == NBIOT_EOK)
        {
            ret = nbiot_mqtt_connect(NBIOT_MQTT_SOCKET_ID, NBIOT_MQTT_CLIENT_ID,
                                     NBIOT_MQTT_USERNAME, NBIOT_MQTT_PASSWORD);
        }
    }
    if (ret != NBIOT_EOK)
    {
        nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
        oled_clear(&oled);
        oled_set_cursor(&oled, 10, 20);
        oled_draw_string(&oled, "MQTT conn fail");
        oled_send_buffer(&oled);
        return ret;
    }
    oled_set_cursor(&oled, 0, 48);
    oled_draw_string(&oled, "MQTT conn OK");
    oled_send_buffer(&oled);

    /* 6. 订阅控制主题与边缘联动规则保留主题，避免把自己上报的传感器数据当作下行指令。 */
    ret = nbiot_mqtt_subscribe(NBIOT_MQTT_SOCKET_ID, 1, CONTROL_MQTT_TOPIC, 1);
    if (ret != NBIOT_EOK)
    {
        nbiot_mqtt_close(NBIOT_MQTT_SOCKET_ID);
        g_nb_mqtt_connected = 0;
        oled_clear(&oled);
        oled_set_cursor(&oled, 0, 60);
        oled_draw_string(&oled, "Subscribe fail");
        oled_send_buffer(&oled);
        return ret;
    }
    (void)nbiot_mqtt_subscribe(NBIOT_MQTT_SOCKET_ID, 2, RULES_MQTT_TOPIC, 1);
    oled_set_cursor(&oled, 0, 60);
    oled_draw_string(&oled, "Subscribed");
    oled_send_buffer(&oled);

    // 可选：等待 2 秒后清屏，准备显示传感器数据
    iwdg_feed();
    delay_ms(2000);
    iwdg_feed();
    oled_clear(&oled);
    oled_send_buffer(&oled);

    return NBIOT_EOK;
}

uint8_t transmission_nbiot_receive_downlink(control_cmd_t *out_cmd, char *rules_buf, size_t rules_cap)
{
    nbiot_mqtt_recv_t message;

    if (out_cmd == NULL)
    {
        return TRANS_RECV_PARSE_ERROR;
    }
    if (nbiot_mqtt_recv(&message) != NBIOT_EOK)
    {
        return TRANS_RECV_NO_DATA;
    }
    if (message.socket_id != NBIOT_MQTT_SOCKET_ID)
    {
        return TRANS_RECV_NO_DATA;
    }
    if (strcmp(message.topic, CONTROL_MQTT_TOPIC) == 0)
    {
        return control_protocol_parse(message.payload, strlen(message.payload), out_cmd)
                   ? TRANS_RECV_OK
                   : TRANS_RECV_PARSE_ERROR;
    }
    if (strcmp(message.topic, RULES_MQTT_TOPIC) == 0)
    {
        size_t plen = strlen(message.payload);
        if (rules_buf == NULL || plen + 1U > rules_cap)
        {
            return TRANS_RECV_PARSE_ERROR;
        }
        memcpy(rules_buf, message.payload, plen + 1U);
        return TRANS_RECV_RULES;
    }
    return TRANS_RECV_NO_DATA;
}

uint8_t transmission_nbiot_receive_control(control_cmd_t *out_cmd)
{
    return transmission_nbiot_receive_downlink(out_cmd, NULL, 0U);
}
