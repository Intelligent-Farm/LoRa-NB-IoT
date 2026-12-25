/**
 * @file    nbiot.c
 * @brief   GA7 NB-IoT 模块硬件控制、统一 AT 事务引擎与 MQTT 接收队列实现
 * @note    AT 指令序列化与响应/URC 反序列化已解耦至 nbiot_protocol.c
 */
#include "nbiot.h"
#include "iwdg.h"

/* ==================== 内部常量与模块状态 ==================== */

/* AT 命令构建缓冲（预留 2 字节给 \r\n，保证不超出底层 UART TX 缓冲上限） */
#define NBIOT_AT_CMD_BUF_SIZE (NBIOT_UART_TX_BUF_SIZE - 2U)
#define NBIOT_MQTT_QUEUE_SIZE 4U
#define NBIOT_CGATT_TIMEOUT_MS 2000U

/* NB-IoT MQTT 连接状态标志 (1=已连接, 0=未连接) */
volatile uint8_t g_nb_mqtt_connected = 0U;

/* 前台单线程复用命令构建缓冲，避免在栈上分配 512~600 字节大数组 */
static char s_at_cmd_buf[NBIOT_AT_CMD_BUF_SIZE];

/* MQTT 异步推送环形缓存：AT 等待与主循环共用，均在前台调用 */
static nbiot_mqtt_recv_t s_mqtt_queue[NBIOT_MQTT_QUEUE_SIZE];
static uint8_t s_mqtt_queue_head = 0U;
static uint8_t s_mqtt_queue_count = 0U;
static uint8_t s_mqtt_queue_error = 0U;

/* ==================== 内部类型：AT 事务回调 ==================== */

typedef enum
{
    NBIOT_WAIT_CONTINUE = 0,
    NBIOT_WAIT_DONE_OK,
    NBIOT_WAIT_DONE_ERROR
} nbiot_wait_action_t;

typedef nbiot_wait_action_t (*nbiot_frame_handler_t)(const char *frame, void *ctx);

/* ==================== URC 保护队列 ==================== */

static void nbiot_on_mqtt_recv(const nbiot_mqtt_recv_t *msg, void *ctx)
{
    (void)ctx;

    if (s_mqtt_queue_count >= NBIOT_MQTT_QUEUE_SIZE)
    {
        s_mqtt_queue_error = 1U;
        return;
    }

    s_mqtt_queue[(s_mqtt_queue_head + s_mqtt_queue_count) % NBIOT_MQTT_QUEUE_SIZE] = *msg;
    s_mqtt_queue_count++;
}

static void nbiot_on_mqtt_recv_error(void *ctx)
{
    (void)ctx;
    s_mqtt_queue_error = 1U;
}

static void nbiot_on_mqtt_stat(const nbiot_mqtt_stat_t *stat, void *ctx)
{
    (void)ctx;

    /* 模块主动上报默认 socket 链路断开，立即同步连接标志以便触发自动重连 */
    if (stat->socket_id == 0)
    {
        g_nb_mqtt_connected = 0U;
    }
}

static const nbiot_urc_handlers_t k_urc_handlers = {
    nbiot_on_mqtt_recv,
    nbiot_on_mqtt_recv_error,
    nbiot_on_mqtt_stat};

/**
 * @brief   在清空 UART 接收缓冲前，提取当前帧中夹带的 +ECMTRECV/+ECMTSTAT 推送
 */
static void nbiot_rx_restart_preserve_mqtt(void)
{
    const char *frame = (const char *)nbiot_uart_rx_get_frame();

    if (frame != NULL && *frame != '\0')
    {
        nbiot_proto_scan_urc(frame, &k_urc_handlers, NULL);
    }
    nbiot_uart_rx_restart();
}

/* ==================== 硬件初始化与统一 AT 事务引擎 ==================== */

/**
 * @brief   NB-IoT 模块硬件引脚初始化（PWR / RESET）
 */
static void nbiot_hw_init(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    NBIOT_PWR_GPIO_CLK_ENABLE();
    NBIOT_RESET_GPIO_CLK_ENABLE();

    gpio_init_struct.GPIO_Pin = NBIOT_PWR_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(NBIOT_PWR_GPIO_PORT, &gpio_init_struct);

    gpio_init_struct.GPIO_Pin = NBIOT_RESET_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(NBIOT_RESET_GPIO_PORT, &gpio_init_struct);

    NBIOT_PWR(1);
    NBIOT_RESET(1);
}

/**
 * @brief   发送 AT 指令并按回调轮询解析响应，确保每帧均保留 MQTT 异步 URC
 * @param   cmd        - 待发送的 AT 指令（不含 \r\n）
 * @param   timeout_ms - 等待超时时间（ms）
 * @param   handler    - 帧处理回调（NULL 表示发送后不等待应答）
 * @param   ctx        - 回调上下文
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
static uint8_t nbiot_send_and_wait(const char *cmd, uint32_t timeout_ms,
                                   nbiot_frame_handler_t handler, void *ctx)
{
    uint8_t *frame;
    nbiot_wait_action_t action;

    if (cmd == NULL)
    {
        return NBIOT_EINVAL;
    }

    nbiot_rx_restart_preserve_mqtt();
    nbiot_uart_printf("%s\r\n", cmd);

    if (handler == NULL || timeout_ms == 0U)
    {
        return NBIOT_EOK;
    }

    while (timeout_ms > 0U)
    {
        frame = nbiot_uart_rx_get_frame();
        if (frame != NULL)
        {
            action = handler((const char *)frame, ctx);
            nbiot_rx_restart_preserve_mqtt();

            if (action == NBIOT_WAIT_DONE_OK)
            {
                return NBIOT_EOK;
            }
            if (action == NBIOT_WAIT_DONE_ERROR)
            {
                return NBIOT_ERROR;
            }
        }
        timeout_ms--;
        iwdg_feed();
        delay_ms(1);
    }

    return NBIOT_TIMEOUT;
}

/* ==================== 各命令响应帧处理器 ==================== */

static nbiot_wait_action_t nbiot_handle_ack_frame(const char *frame, void *ctx)
{
    const char *ack = (const char *)ctx;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_has_token(frame, ack))
    {
        return NBIOT_WAIT_DONE_OK;
    }
    return NBIOT_WAIT_CONTINUE;
}

static uint8_t nbiot_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout)
{
    if (ack != NULL && ack[0] == '\0')
    {
        return NBIOT_EINVAL;
    }
    return nbiot_send_and_wait(cmd, timeout,
                               (ack != NULL) ? nbiot_handle_ack_frame : NULL,
                               (void *)ack);
}

typedef struct
{
    nbiot_csq_t value;
    uint8_t got_value;
} nbiot_csq_ctx_t;

static nbiot_wait_action_t nbiot_handle_csq_frame(const char *frame, void *ctx)
{
    nbiot_csq_ctx_t *c = (nbiot_csq_ctx_t *)ctx;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_parse_csq(frame, &c->value))
    {
        c->got_value = 1U;
    }
    if (nbiot_proto_has_ok(frame))
    {
        return c->got_value ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

typedef struct
{
    nbiot_creg_stat_t value;
    uint8_t got_value;
} nbiot_creg_ctx_t;

static nbiot_wait_action_t nbiot_handle_creg_frame(const char *frame, void *ctx)
{
    nbiot_creg_ctx_t *c = (nbiot_creg_ctx_t *)ctx;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_parse_creg(frame, &c->value))
    {
        c->got_value = 1U;
    }
    if (nbiot_proto_has_ok(frame))
    {
        return c->got_value ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

typedef struct
{
    uint8_t attached;
    uint8_t got_value;
} nbiot_cgatt_ctx_t;

static nbiot_wait_action_t nbiot_handle_cgatt_frame(const char *frame, void *ctx)
{
    nbiot_cgatt_ctx_t *c = (nbiot_cgatt_ctx_t *)ctx;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_parse_cgatt(frame, &c->attached))
    {
        c->got_value = 1U;
    }
    if (nbiot_proto_has_ok(frame))
    {
        return (c->got_value && c->attached == 1U) ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

typedef struct
{
    nbiot_datetime_t dt;
    uint8_t got_time;
} nbiot_cclk_ctx_t;

static nbiot_wait_action_t nbiot_handle_cclk_frame(const char *frame, void *ctx)
{
    nbiot_cclk_ctx_t *c = (nbiot_cclk_ctx_t *)ctx;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_parse_cclk(frame, &c->dt))
    {
        c->got_time = 1U;
    }
    if (nbiot_proto_has_ok(frame))
    {
        return c->got_time ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

static nbiot_wait_action_t nbiot_handle_mqtt_open_frame(const char *frame, void *ctx)
{
    uint8_t socket_id = *(const uint8_t *)ctx;
    nbiot_mqtt_open_res_t res;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_find_mqtt_open(frame, socket_id, &res))
    {
        return (res.result == 0) ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

static nbiot_wait_action_t nbiot_handle_mqtt_conn_frame(const char *frame, void *ctx)
{
    uint8_t socket_id = *(const uint8_t *)ctx;
    nbiot_mqtt_conn_res_t res;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_find_mqtt_connect(frame, socket_id, &res))
    {
        if (res.has_connack && res.result == 0 && res.connack == 0)
        {
            g_nb_mqtt_connected = 1U;
            return NBIOT_WAIT_DONE_OK;
        }
        return NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

typedef struct
{
    uint8_t socket_id;
    uint16_t msgid;
    uint8_t qos;
} nbiot_mqtt_sub_ctx_t;

static nbiot_wait_action_t nbiot_handle_mqtt_sub_frame(const char *frame, void *ctx)
{
    const nbiot_mqtt_sub_ctx_t *req = (const nbiot_mqtt_sub_ctx_t *)ctx;
    nbiot_mqtt_sub_res_t res;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_find_mqtt_subscribe(frame, req->socket_id, req->msgid, &res))
    {
        if (res.has_granted_qos && res.result == 0 &&
            res.granted_qos >= 0 && res.granted_qos <= 2 &&
            res.granted_qos <= (int)req->qos)
        {
            return NBIOT_WAIT_DONE_OK;
        }
        return NBIOT_WAIT_DONE_ERROR;
    }
    return NBIOT_WAIT_CONTINUE;
}

typedef struct
{
    uint8_t socket_id;
    uint16_t msgid;
    uint8_t got_status;
    int result_val;
} nbiot_mqtt_pub_ctx_t;

static nbiot_wait_action_t nbiot_handle_mqtt_pub_frame(const char *frame, void *ctx)
{
    nbiot_mqtt_pub_ctx_t *c = (nbiot_mqtt_pub_ctx_t *)ctx;
    nbiot_mqtt_pub_res_t res;

    if (nbiot_proto_has_error(frame))
    {
        return NBIOT_WAIT_DONE_ERROR;
    }
    if (nbiot_proto_find_mqtt_publish(frame, c->socket_id, c->msgid, &res))
    {
        c->got_status = 1U;
        c->result_val = res.result;
    }
    if (nbiot_proto_has_ok(frame))
    {
        if (c->got_status)
        {
            return (c->result_val == 0) ? NBIOT_WAIT_DONE_OK : NBIOT_WAIT_DONE_ERROR;
        }
        return NBIOT_WAIT_DONE_OK;
    }
    return NBIOT_WAIT_CONTINUE;
}

/* ==================== 公开接口实现 ==================== */

/**
 * @brief   转义 JSON 字符串用于 AT 指令（兼容接口，转发至协议层）
 */
int escape_json_for_at(char *dst, size_t dst_len, const char *src)
{
    return nbiot_proto_escape_json(dst, dst_len, src);
}

/**
 * @brief   NB-IoT 模块初始化（硬复位 + UART 初始化 + AT 握手 + 关闭回显）
 * @param   baudrate - UART 波特率
 * @retval  NBIOT_EOK / NBIOT_ERROR
 */
uint8_t nbiot_init(uint32_t baudrate)
{
    nbiot_hw_init();

    /* 硬件复位模块并等待启动稳定 */
    iwdg_feed();
    NBIOT_RESET(0);
    delay_ms(300);
    NBIOT_RESET(1);
    iwdg_feed();
    delay_ms(2000);
    iwdg_feed();

    nbiot_uart_init(baudrate);
    if (nbiot_at_test() != NBIOT_EOK)
    {
        return NBIOT_ERROR;
    }

    nbiot_echo_config(NBIOT_DISABLE);
    return NBIOT_EOK;
}

/**
 * @brief   NB-IoT AT 连通性测试（最多重试 10 次）
 * @retval  NBIOT_EOK / NBIOT_ERROR
 */
uint8_t nbiot_at_test(void)
{
    uint8_t i;

    for (i = 0U; i < 10U; i++)
    {
        if (nbiot_send_at_cmd("AT", "OK", NBIOT_AT_TIMEOUT) == NBIOT_EOK)
        {
            return NBIOT_EOK;
        }
    }
    return NBIOT_ERROR;
}

/**
 * @brief   NB-IoT 指令回显配置
 * @param   enable - NBIOT_DISABLE / NBIOT_ENABLE
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_EINVAL
 */
uint8_t nbiot_echo_config(nbiot_enable_t enable)
{
    if (nbiot_proto_build_echo(enable, s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }
    return (nbiot_send_at_cmd(s_at_cmd_buf, "OK", NBIOT_AT_TIMEOUT) == NBIOT_EOK)
               ? NBIOT_EOK
               : NBIOT_ERROR;
}

/**
 * @brief   NB-IoT 模块软件复位
 * @retval  NBIOT_EOK / NBIOT_ERROR
 */
uint8_t nbiot_sw_reset(void)
{
    return (nbiot_send_at_cmd("AT+NRB", "OK", NBIOT_LONG_TIMEOUT) == NBIOT_EOK)
               ? NBIOT_EOK
               : NBIOT_ERROR;
}

/**
 * @brief   检查 SIM 卡状态
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT
 */
uint8_t nbiot_check_sim(void)
{
    return nbiot_send_at_cmd("AT+CPIN?", "READY", NBIOT_AT_TIMEOUT);
}

/**
 * @brief   查询 NB-IoT 信号质量
 * @param   csq - 输出信号质量结构体指针
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_get_csq(nbiot_csq_t *csq)
{
    nbiot_csq_ctx_t ctx = {{0, 0}, 0U};
    uint8_t ret;

    if (csq == NULL)
    {
        return NBIOT_EINVAL;
    }

    ret = nbiot_send_and_wait("AT+CSQ", NBIOT_AT_TIMEOUT, nbiot_handle_csq_frame, &ctx);
    if (ret == NBIOT_EOK)
    {
        *csq = ctx.value;
    }
    return ret;
}

/**
 * @brief   查询 NB-IoT 网络注册状态
 * @param   stat - 输出注册状态枚举指针
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_get_creg(nbiot_creg_stat_t *stat)
{
    nbiot_creg_ctx_t ctx = {NBIOT_CREG_NOT_REGISTERED, 0U};
    uint8_t ret;

    if (stat == NULL)
    {
        return NBIOT_EINVAL;
    }

    ret = nbiot_send_and_wait("AT+CREG?", NBIOT_AT_TIMEOUT, nbiot_handle_creg_frame, &ctx);
    if (ret == NBIOT_EOK)
    {
        *stat = ctx.value;
    }
    return ret;
}

/**
 * @brief   发起网络附着（AT+CGATT=1）
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT
 */
uint8_t nbiot_attach_network(void)
{
    return nbiot_send_at_cmd("AT+CGATT=1", "OK", NBIOT_LONG_TIMEOUT);
}

/**
 * @brief   查询 NB-IoT 是否已完成网络附着（AT+CGATT?）
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT
 */
uint8_t nbiot_is_attached(void)
{
    nbiot_cgatt_ctx_t ctx = {0U, 0U};
    return nbiot_send_and_wait("AT+CGATT?", NBIOT_CGATT_TIMEOUT_MS, nbiot_handle_cgatt_frame, &ctx);
}

/**
 * @brief   请求网络附着并轮询等待直到附着成功或超时
 * @param   timeout_ms - 最长等待时长（ms）
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT
 */
uint8_t nbiot_wait_attached(uint32_t timeout_ms)
{
    uint32_t start = get_ms();

    if (nbiot_attach_network() != NBIOT_EOK)
    {
        return NBIOT_ERROR;
    }

    while ((get_ms() - start) < timeout_ms)
    {
        if (nbiot_is_attached() == NBIOT_EOK)
        {
            return NBIOT_EOK;
        }
        delay_ms(1000);
    }

    return NBIOT_TIMEOUT;
}

/**
 * @brief   打开 MQTT 网络连接
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_open(uint8_t socket_id, const char *host, uint16_t port)
{
    if (nbiot_proto_build_mqtt_open(socket_id, host, port,
                                    s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }
    return nbiot_send_and_wait(s_at_cmd_buf, NBIOT_MQTT_TIMEOUT,
                               nbiot_handle_mqtt_open_frame, &socket_id);
}

/**
 * @brief   MQTT 登录连接
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_connect(uint8_t socket_id, const char *clientid,
                           const char *username, const char *password)
{
    if (nbiot_proto_build_mqtt_connect(socket_id, clientid, username, password,
                                       s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }

    g_nb_mqtt_connected = 0U;
    return nbiot_send_and_wait(s_at_cmd_buf, NBIOT_MQTT_TIMEOUT,
                               nbiot_handle_mqtt_conn_frame, &socket_id);
}

/**
 * @brief   MQTT 订阅主题
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_subscribe(uint8_t socket_id, uint16_t msgid,
                             const char *topic, uint8_t qos)
{
    nbiot_mqtt_sub_ctx_t req;

    if (nbiot_proto_build_mqtt_subscribe(socket_id, msgid, topic, qos,
                                         s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }

    req.socket_id = socket_id;
    req.msgid = msgid;
    req.qos = qos;
    return nbiot_send_and_wait(s_at_cmd_buf, NBIOT_MQTT_TIMEOUT,
                               nbiot_handle_mqtt_sub_frame, &req);
}

/**
 * @brief   MQTT 文本负载发布消息
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_publish(uint8_t socket_id, uint16_t msgid,
                           uint8_t qos, uint8_t retain,
                           const char *topic, const char *payload)
{
    nbiot_mqtt_pub_ctx_t ctx;

    if (nbiot_proto_build_mqtt_publish(socket_id, msgid, qos, retain, topic, payload,
                                       s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }

    ctx.socket_id = socket_id;
    ctx.msgid = msgid;
    ctx.got_status = 0U;
    ctx.result_val = -1;
    return nbiot_send_and_wait(s_at_cmd_buf, NBIOT_AT_TIMEOUT,
                               nbiot_handle_mqtt_pub_frame, &ctx);
}

/**
 * @brief   MQTT 十六进制负载发布消息（负载不加双引号）
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_publish_hex(uint8_t socket_id, uint16_t msgid,
                               uint8_t qos, uint8_t retain,
                               const char *topic, const char *payload_hex)
{
    nbiot_mqtt_pub_ctx_t ctx;

    if (nbiot_proto_build_mqtt_publish_hex(socket_id, msgid, qos, retain, topic, payload_hex,
                                           s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }

    ctx.socket_id = socket_id;
    ctx.msgid = msgid;
    ctx.got_status = 0U;
    ctx.result_val = -1;
    return nbiot_send_and_wait(s_at_cmd_buf, NBIOT_AT_TIMEOUT,
                               nbiot_handle_mqtt_pub_frame, &ctx);
}

/**
 * @brief   关闭 MQTT 连接
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_mqtt_close(uint8_t socket_id)
{
    uint8_t ret;

    if (nbiot_proto_build_mqtt_close(socket_id, s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }

    ret = nbiot_send_at_cmd(s_at_cmd_buf, "OK", NBIOT_AT_TIMEOUT);
    if (ret == NBIOT_EOK)
    {
        g_nb_mqtt_connected = 0U;
    }
    return ret;
}

/**
 * @brief   接收一条已缓存或刚到达的 MQTT 消息
 * @param   recv - 输出接收消息结构体指针
 * @retval  NBIOT_EOK    - 成功提取一条消息
 *          NBIOT_EBUSY  - 暂无消息
 *          NBIOT_ERROR  - 帧解析异常或队列溢出
 *          NBIOT_EINVAL - 参数为空
 */
uint8_t nbiot_mqtt_recv(nbiot_mqtt_recv_t *recv)
{
    uint8_t had_frame = 0U;

    if (recv == NULL)
    {
        return NBIOT_EINVAL;
    }

    /* 先交付已缓存消息，避免等待新帧，也不覆盖尚未消费的指令 */
    if (s_mqtt_queue_count == 0U && nbiot_uart_rx_get_frame() != NULL)
    {
        had_frame = 1U;
        nbiot_rx_restart_preserve_mqtt();
    }

    if (s_mqtt_queue_count != 0U)
    {
        *recv = s_mqtt_queue[s_mqtt_queue_head];
        s_mqtt_queue_head = (uint8_t)((s_mqtt_queue_head + 1U) % NBIOT_MQTT_QUEUE_SIZE);
        s_mqtt_queue_count--;
        return NBIOT_EOK;
    }

    if (s_mqtt_queue_error || had_frame)
    {
        s_mqtt_queue_error = 0U;
        return NBIOT_ERROR;
    }

    return NBIOT_EBUSY;
}

/**
 * @brief   通过 AT+CCLK? 获取网络时间并转换为 Unix 时间戳
 * @param   timestamp - 输出参数，返回计算得到的 Unix 时间戳
 * @retval  NBIOT_EOK / NBIOT_ERROR / NBIOT_TIMEOUT / NBIOT_EINVAL
 */
uint8_t nbiot_get_timestamp(uint32_t *timestamp)
{
    nbiot_cclk_ctx_t ctx = {{0U, 0U, 0U, 0U, 0U, 0U, '+', 0U}, 0U};
    uint8_t ret;

    if (timestamp == NULL)
    {
        return NBIOT_EINVAL;
    }

    ret = nbiot_send_and_wait("AT+CCLK?", NBIOT_AT_TIMEOUT, nbiot_handle_cclk_frame, &ctx);
    if (ret != NBIOT_EOK)
    {
        return ret;
    }

    return nbiot_proto_datetime_to_unix(&ctx.dt, timestamp) ? NBIOT_EOK : NBIOT_ERROR;
}
