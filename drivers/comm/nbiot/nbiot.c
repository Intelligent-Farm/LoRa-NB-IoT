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

/**
 * @brief  MQTT 下行消息 URC 回调：将消息压入前台环形缓存队列
 * @param[in] msg 解析完成的 MQTT 接收消息指针
 * @param[in] ctx 回调上下文指针（未使用）
 */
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

/**
 * @brief  MQTT 下行消息解析异常回调：置位队列错误标志
 * @param[in] ctx 回调上下文指针（未使用）
 */
static void nbiot_on_mqtt_recv_error(void *ctx)
{
    (void)ctx;
    s_mqtt_queue_error = 1U;
}

/**
 * @brief  MQTT 链路状态 URC 回调：默认 socket 断连时清除在线标志
 * @param[in] stat 链路状态结构体指针
 * @param[in] ctx  回调上下文指针（未使用）
 */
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
 * @brief  在清空 UART 接收缓冲前，等待正在接收的在途帧完成并提取其中夹带的 `+ECMTRECV`/`+ECMTSTAT` 推送
 */
static void nbiot_rx_restart_preserve_mqtt(void)
{
    uint8_t wait_ms = 30U;
    const char *frame;

    /* 若 USART3 正在接收一帧（尚未满 20 ms 断帧超时），先等待当前帧落盘再扫描 URC，
     * 防止后续 AT 指令清空缓冲时抹掉紧随上报到达的自动下发控制指令 */
    while (nbiot_uart_rx_is_receiving() && wait_ms-- > 0U)
    {
        iwdg_feed();
        delay_ms(1);
    }

    frame = (const char *)nbiot_uart_rx_get_frame();
    if (frame != NULL && *frame != '\0')
    {
        nbiot_proto_scan_urc(frame, &k_urc_handlers, NULL);
    }
    nbiot_uart_rx_restart();
}

/* ==================== 硬件初始化与统一 AT 事务引擎 ==================== */

/**
 * @brief  NB-IoT 模块硬件引脚初始化（PWR / RESET）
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
 * @brief  发送 AT 指令并按回调轮询解析响应，确保每帧均保留 MQTT 异步 URC
 * @param[in]     cmd        待发送的 AT 指令（不含 `\r\n`）
 * @param[in]     timeout_ms 等待超时时间（单位：毫秒）
 * @param[in]     handler    帧处理回调（传入 NULL 表示发送后不等待应答）
 * @param[in,out] ctx        回调上下文指针
 * @retval NBIOT_EOK     命令完成并成功
 * @retval NBIOT_ERROR   收到错误应答或业务校验失败
 * @retval NBIOT_TIMEOUT 等待应答超时
 * @retval NBIOT_EINVAL  命令字符串为空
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

/**
 * @brief  通用关键词应答帧处理器
 * @param[in] frame 模块接收帧字符串
 * @param[in] ctx   期望匹配的子串指针（const char *）
 * @retval NBIOT_WAIT_DONE_OK    匹配到期望应答
 * @retval NBIOT_WAIT_DONE_ERROR 收到模块错误应答
 * @retval NBIOT_WAIT_CONTINUE   未命中，继续等待下一帧
 */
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

/**
 * @brief  发送 AT 指令并等待指定应答关键词
 * @param[in] cmd     AT 指令字符串（不含 `\r\n`）
 * @param[in] ack     期望匹配的应答子串（传入 NULL 表示不等待）
 * @param[in] timeout 等待超时时间（单位：毫秒）
 * @retval NBIOT_EOK     成功
 * @retval NBIOT_EINVAL  参数非法
 * @retval NBIOT_ERROR   模块返回错误
 * @retval NBIOT_TIMEOUT 等待超时
 */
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

/**
 * @brief  `AT+CSQ` 响应帧处理器
 * @param[in]     frame 模块接收帧字符串
 * @param[in,out] ctx   nbiot_csq_ctx_t 上下文指针
 * @retval NBIOT_WAIT_DONE_OK    成功解析 `+CSQ` 并收到 `"OK"`
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或 `"OK"` 前未解析到有效值
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+CREG?` 响应帧处理器
 * @param[in]     frame 模块接收帧字符串
 * @param[in,out] ctx   nbiot_creg_ctx_t 上下文指针
 * @retval NBIOT_WAIT_DONE_OK    成功解析 `+CREG` 并收到 `"OK"`
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或 `"OK"` 前未解析到有效值
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+CGATT?` 响应帧处理器
 * @param[in]     frame 模块接收帧字符串
 * @param[in,out] ctx   nbiot_cgatt_ctx_t 上下文指针
 * @retval NBIOT_WAIT_DONE_OK    收到 `"OK"` 且已附着（`attached == 1`）
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误、未附着或未解析到状态
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+CCLK?` 响应帧处理器
 * @param[in]     frame 模块接收帧字符串
 * @param[in,out] ctx   nbiot_cclk_ctx_t 上下文指针
 * @retval NBIOT_WAIT_DONE_OK    成功解析 `+CCLK` 并收到 `"OK"`
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或 `"OK"` 前未解析到有效时间
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+ECMTOPEN` 响应帧处理器
 * @param[in] frame 模块接收帧字符串
 * @param[in] ctx   目标 socket_id 指针（const uint8_t *）
 * @retval NBIOT_WAIT_DONE_OK    目标 socket 打开成功（`result == 0`）
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或打开失败
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+ECMTCONN` 响应帧处理器（连接成功时置位 g_nb_mqtt_connected）
 * @param[in] frame 模块接收帧字符串
 * @param[in] ctx   目标 socket_id 指针（const uint8_t *）
 * @retval NBIOT_WAIT_DONE_OK    目标 socket 登录成功（`result == 0` 且 `connack == 0`）
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或登录失败
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+ECMTSUB` 响应帧处理器
 * @param[in] frame 模块接收帧字符串
 * @param[in] ctx   nbiot_mqtt_sub_ctx_t 请求上下文指针
 * @retval NBIOT_WAIT_DONE_OK    订阅成功且返回合法协商 QoS
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或订阅被拒绝
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

/**
 * @brief  `AT+ECMTPUB` 响应帧处理器
 * @param[in]     frame 模块接收帧字符串
 * @param[in,out] ctx   nbiot_mqtt_pub_ctx_t 上下文指针
 * @retval NBIOT_WAIT_DONE_OK    收到 `"OK"` 且发布结果正常（或仅返回 `"OK"`）
 * @retval NBIOT_WAIT_DONE_ERROR 收到错误或发布结果非 0
 * @retval NBIOT_WAIT_CONTINUE   等待后续帧
 */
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

int escape_json_for_at(char *dst, size_t dst_len, const char *src)
{
    return nbiot_proto_escape_json(dst, dst_len, src);
}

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

uint8_t nbiot_at_probe(uint32_t timeout_ms)
{
    return nbiot_send_at_cmd("AT", "OK", timeout_ms);
}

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

uint8_t nbiot_sw_reset(void)
{
    return (nbiot_send_at_cmd("AT+NRB", "OK", NBIOT_LONG_TIMEOUT) == NBIOT_EOK)
               ? NBIOT_EOK
               : NBIOT_ERROR;
}

uint8_t nbiot_check_sim(void)
{
    return nbiot_send_at_cmd("AT+CPIN?", "READY", NBIOT_AT_TIMEOUT);
}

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

uint8_t nbiot_attach_network(void)
{
    return nbiot_send_at_cmd("AT+CGATT=1", "OK", NBIOT_LONG_TIMEOUT);
}

uint8_t nbiot_is_attached(void)
{
    nbiot_cgatt_ctx_t ctx = {0U, 0U};
    return nbiot_send_and_wait("AT+CGATT?", NBIOT_CGATT_TIMEOUT_MS, nbiot_handle_cgatt_frame, &ctx);
}

uint8_t nbiot_wait_attached(uint32_t timeout_ms)
{
    uint32_t start;

    if (nbiot_attach_network() != NBIOT_EOK)
    {
        return NBIOT_ERROR;
    }

    start = get_ms();
    do
    {
        if (nbiot_is_attached() == NBIOT_EOK)
        {
            return NBIOT_EOK;
        }
        iwdg_feed();
        delay_ms(1000);
        iwdg_feed();
    } while ((uint32_t)(get_ms() - start) < timeout_ms);

    return NBIOT_TIMEOUT;
}

uint8_t nbiot_disable_sleep(void)
{
    uint8_t ok = 1U;

    /* 关闭 PSM 省电模式（AT+CPSMS=0，防止空闲时关闭射频接收机） */
    if (nbiot_send_at_cmd("AT+CPSMS=0", "OK", 1500U) != NBIOT_EOK)
    {
        ok = 0U;
    }
    /* 关闭 NB-S1 eDRX 扩展不连续接收（AT+CEDRXS=0,5，避免数十秒寻呼延迟） */
    if (nbiot_send_at_cmd("AT+CEDRXS=0,5", "OK", 1500U) != NBIOT_EOK)
    {
        ok = 0U;
    }
    /* 关闭芯片 PMU 睡眠（AT+ECPMUCFG=0，保持串口与下行 URC 随时唤醒） */
    if (nbiot_send_at_cmd("AT+ECPMUCFG=0", "OK", 1500U) != NBIOT_EOK)
    {
        ok = 0U;
    }

    return ok ? NBIOT_EOK : NBIOT_ERROR;
}

uint8_t nbiot_mqtt_set_keepalive(uint8_t socket_id, uint16_t keepalive_s)
{
    if (nbiot_proto_build_mqtt_keepalive(socket_id, keepalive_s,
                                         s_at_cmd_buf, sizeof(s_at_cmd_buf)) < 0)
    {
        return NBIOT_EINVAL;
    }
    return nbiot_send_at_cmd(s_at_cmd_buf, "OK", NBIOT_AT_TIMEOUT);
}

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
