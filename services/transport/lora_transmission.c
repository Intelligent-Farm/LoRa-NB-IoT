/**
 * @file    lora_transmission.c
 * @brief   LoRa（E22-T）传输适配层实现（三节点定点/透传数据、控制指令、ACK 回执与开机参数下发）
 */
#include "lora_transmission.h"
#include <stdio.h>
#include "iwdg.h"

static uint8_t lora_startup(uint32_t baudrate);

/**
 * @brief  将已编码的 JSON 字符串按当前传输模式（定点/透传）发送至目标地址与信道
 * @param[in] dst_addr    定点模式下的目标 16 位地址
 * @param[in] dst_channel 定点模式下的目标信道号
 * @param[in] json        待发送的 JSON 字符串（不含末尾 `\r\n`）
 * @retval TRANS_OK        发送成功
 * @retval TRANS_BUSY      LoRa 模块正忙（AUX 低电平）
 * @retval TRANS_TRUNCATED 发送超长已截断
 * @retval TRANS_ERROR     格式化或串口发送失败
 */
static uint8_t lora_send_json_to(uint16_t dst_addr, uint8_t dst_channel, const char *json)
{
    char frame[256];
    int len;
    uint8_t lora_ret;

    if (json == NULL)
    {
        return TRANS_ERROR;
    }

    if (lora_free() == LORA_EBUSY)
    {
        return TRANS_BUSY;
    }

    if (APP_LORA_TMODE == LORA_TMODE_DT)
    {
        len = snprintf(frame, sizeof(frame), "%s\r\n", json);
        if (len <= 0 || (size_t)len >= sizeof(frame))
        {
            return TRANS_ERROR;
        }
        lora_ret = lora_send_directed(dst_addr, dst_channel,
                                      (const uint8_t *)frame, (uint16_t)len);
    }
    else
    {
        lora_ret = lora_uart_printf("%s\r\n", json);
    }

    switch (lora_ret)
    {
    case LORA_PRINTF_OK:
        return TRANS_OK;
    case LORA_PRINTF_ERR_TRUNCATED:
        return TRANS_TRUNCATED;
    default:
        return TRANS_ERROR;
    }
}

uint8_t transmission_lora_init(void)
{
    uint8_t ret = lora_startup(APP_LORA_UART_BAUDRATE);
    oled_clear(&oled);
    return (ret == LORA_EOK) ? TRANS_OK : TRANS_ERROR;
}

uint8_t transmission_lora_send(const sensor_data_t *data)
{
    char json_buf[252];
    int len;

    if (data == NULL || !data->data_valid)
    {
        return TRANS_NO_DATA;
    }

    len = pack_json(data, json_buf, sizeof(json_buf));
    if (len == -1)
    {
        return TRANS_ERROR;
    }

    return lora_send_json_to(APP_LORA_ADDR_GATEWAY, APP_LORA_CHANNEL, json_buf);
}

uint8_t transmission_lora_receive_uplink(sensor_data_t *out_data, control_ack_t *out_ack)
{
    uint8_t *frame;
    const char *start;
    size_t len;
    control_ack_t ack;

    if (out_data == NULL && out_ack == NULL)
    {
        return TRANS_RECV_PARSE_ERROR;
    }

    frame = lora_uart_rx_get_frame();
    if (frame == NULL)
    {
        return TRANS_RECV_NO_DATA;
    }

    /* 裁剪首尾空白并静默过滤空帧/非 '{' 杂波，避免误报 Parse Error */
    if (!lora_proto_extract_json_frame(frame, lora_uart_rx_get_frame_len(), &start, &len))
    {
        lora_uart_rx_restart();
        return TRANS_RECV_NO_DATA;
    }

    /* 1. 优先识别控制执行回执 ACK 帧，避免与传感 JSON 混淆误报 Parse Error */
    if (control_ack_parse(start, len, &ack))
    {
        lora_uart_rx_restart();
        if (out_ack != NULL)
        {
            *out_ack = ack;
            return TRANS_RECV_ACK;
        }
        return TRANS_RECV_NO_DATA;
    }

    /* 2. 按传感器 JSON 解包 */
    if (out_data != NULL && unpack_json(start, out_data))
    {
        lora_uart_rx_restart();
        return TRANS_RECV_OK;
    }

    lora_uart_rx_restart();
    return TRANS_RECV_PARSE_ERROR;
}

uint8_t transmission_lora_receive(sensor_data_t *out_data)
{
    return transmission_lora_receive_uplink(out_data, NULL);
}

uint8_t transmission_lora_is_ready(void)
{
    return (lora_free() == LORA_EOK) ? 1U : 0U;
}

void transmission_lora_flush_rx(void)
{
    uint8_t wait_ms = 50U;

    /* 若模块恰好正在向串口吐出数据，稍等片刻让本帧输出完毕后再整体清空，避免截断半帧 */
    while (lora_free() == LORA_EBUSY && wait_ms-- > 0U)
    {
        delay_ms(1);
    }
    lora_uart_rx_restart();
}

uint8_t transmission_lora_send_control(const control_cmd_t *cmd)
{
    char json[CONTROL_JSON_MAX_LEN + 1U];

    if (control_protocol_pack(cmd, json, sizeof(json)) < 0)
    {
        return TRANS_ERROR;
    }

    return lora_send_json_to(APP_LORA_ADDR_ACTUATOR, APP_LORA_CHANNEL, json);
}

uint8_t transmission_lora_receive_control(control_cmd_t *out_cmd)
{
    uint8_t *frame;
    const char *start;
    size_t len;
    control_ack_t ignored_ack;
    int parsed;

    if (out_cmd == NULL)
    {
        return TRANS_RECV_PARSE_ERROR;
    }
    frame = lora_uart_rx_get_frame();
    if (frame == NULL)
    {
        return TRANS_RECV_NO_DATA;
    }

    /* 裁剪首尾空白并静默丢弃空帧/非 '{' 起始的串口杂波，避免误报 Control error */
    if (!lora_proto_extract_json_frame(frame, lora_uart_rx_get_frame_len(), &start, &len))
    {
        lora_uart_rx_restart();
        return TRANS_RECV_NO_DATA;
    }

    /* 若旁听到其他节点的 ACK 回执帧，静默忽略不报 Control error */
    if (control_ack_parse(start, len, &ignored_ack))
    {
        lora_uart_rx_restart();
        return TRANS_RECV_NO_DATA;
    }

    parsed = control_protocol_parse(start, len, out_cmd);
    lora_uart_rx_restart();
    return parsed ? TRANS_RECV_OK : TRANS_RECV_PARSE_ERROR;
}

uint8_t transmission_lora_send_control_ack(const control_ack_t *ack)
{
    char json[CONTROL_ACK_JSON_MAX_LEN + 1U];

    if (control_ack_pack(ack, json, sizeof(json)) < 0)
    {
        return TRANS_ERROR;
    }

    return lora_send_json_to(APP_LORA_ADDR_GATEWAY, APP_LORA_CHANNEL, json);
}

/**
 * @brief  执行 E22-T LoRa 开机启动界面提示、硬件握手与射频参数批量下发
 * @param[in] baudrate LoRa 传输模式串口通信波特率
 * @retval LORA_EOK    启动与配置成功
 * @retval LORA_ERROR  握手或配置失败
 * @retval LORA_EINVAL 射频配置参数非法
 */
static uint8_t lora_startup(uint32_t baudrate)
{
    uint8_t ret;

    iwdg_feed();
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT);
    oled_set_cursor(&oled, 0, 25);
    oled_draw_string(&oled, "*******************");
    oled_set_cursor(&oled, 0, 40);
    oled_draw_string(&oled, "<<<<   LoRa   >>>>");
    oled_set_cursor(&oled, 0, 55);
    oled_draw_string(&oled, "*******************");
    oled_send_buffer(&oled);
    delay_ms(500);
    iwdg_feed();

    oled_clear(&oled);
    /* 1. 硬件初始化与型号查询握手（配置模式固定 9600 8N1） */
    ret = lora_init(baudrate);
    if (ret != LORA_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 25);
        oled_draw_string(&oled, "LoRa err!");
        oled_send_buffer(&oled);
        delay_ms(500);
        iwdg_feed();
        return ret;
    }

    /* 2. 下发当前角色的 E22-T 运行参数配置（集中定义于 app_config.h） */
    {
        const lora_config_t cfg = {
            .addr = APP_LORA_LOCAL_ADDR,
            .netid = APP_LORA_NETID,
            .channel = APP_LORA_CHANNEL,
            .wlrate = APP_LORA_WLRATE,
            .tpower = APP_LORA_TPOWER,
            .tmode = APP_LORA_TMODE,
            .packet_len = APP_LORA_PACKET_LEN,
            .lbt = APP_LORA_LBT,
            .drssi = APP_LORA_DRSSI,
            .router = APP_LORA_ROUTER,
            .uartrate = APP_LORA_UARTRATE,
            .uartpari = APP_LORA_UARTPARI};
        ret = lora_apply_config(&cfg);
    }

    /* 3. 检查配置是否全部成功 */
    if (ret != LORA_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 25);
        oled_draw_string(&oled, "LoRa err!");
        oled_send_buffer(&oled);
        delay_ms(500);
        iwdg_feed();
        return ret;
    }
    else
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 40);
        oled_draw_string(&oled, "LoRa ok!");
        oled_send_buffer(&oled);
        delay_ms(500);
    }

    iwdg_feed();
    transmission_lora_flush_rx();
    return LORA_EOK;
}
