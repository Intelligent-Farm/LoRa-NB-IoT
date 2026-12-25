/**
 * @file    lora_transmission.c
 * @brief   LoRa 传输适配层实现（传感数据/控制指令编解码收发与开机参数下发）
 */
#include "lora_transmission.h"

static uint8_t lora_startup(uint32_t baudrate);

uint8_t transmission_lora_init(void)
{
    uint8_t ret = lora_startup(APP_LORA_UART_BAUDRATE);
    oled_clear(&oled);
    return ret == LORA_EOK ? TRANS_OK : TRANS_ERROR;
}

uint8_t transmission_lora_send(const sensor_data_t *data)
{
    char json_buf[256];
    int len;
    uint8_t ret_lora;

    if (data == NULL || !data->data_valid)
        return TRANS_NO_DATA;

    len = pack_json(data, json_buf, sizeof(json_buf));
    if (len == -1)
        return TRANS_ERROR;

    /* ----- LoRa 发送 ----- */
    if (lora_free() == LORA_EBUSY)
    {
        ret_lora = TRANS_BUSY;
    }
    else
    {
        uint8_t lora_ret = lora_uart_printf("%s\r\n", json_buf);
        switch (lora_ret)
        {
        case LORA_PRINTF_OK:
            ret_lora = TRANS_OK;
            break;
        case LORA_PRINTF_ERR_TRUNCATED:
            ret_lora = TRANS_TRUNCATED;
            break;
        default:
            ret_lora = TRANS_ERROR;
            break;
        }
    }

    /* 根据 LoRa 发送结果返回 */
    return ret_lora;
}

uint8_t transmission_lora_receive(sensor_data_t *out_data)
{
    uint8_t *frame;
    const char *start;
    size_t len;

    if (out_data == NULL)
        return TRANS_RECV_PARSE_ERROR;

    /* ----- LoRa 接收 ----- */
    frame = lora_uart_rx_get_frame();
    if (frame != NULL)
    {
        /* 裁剪首尾空白并静默过滤空帧/非 '{' 杂波，避免误报 Parse Error */
        if (!lora_proto_extract_json_frame(frame, lora_uart_rx_get_frame_len(), &start, &len))
        {
            lora_uart_rx_restart();
            return TRANS_RECV_NO_DATA;
        }
        if (!unpack_json(start, out_data))
        {
            lora_uart_rx_restart();
            return TRANS_RECV_PARSE_ERROR;
        }
        else
        {
            lora_uart_rx_restart();
            return TRANS_RECV_OK;
        }
    }
    return TRANS_RECV_NO_DATA;
}

uint8_t transmission_lora_is_ready(void)
{
    return (lora_free() == LORA_EOK) ? 1 : 0;
}

void transmission_lora_flush_rx(void)
{
    uint8_t wait_ms = 50;

    /* 若模块恰好正在向串口吐出数据，稍等片刻让本帧输出完毕后再整体清空，避免截断半帧 */
    while (lora_free() == LORA_EBUSY && wait_ms-- > 0)
    {
        delay_ms(1);
    }
    lora_uart_rx_restart();
}

uint8_t transmission_lora_send_control(const control_cmd_t *cmd)
{
    char json[CONTROL_JSON_MAX_LEN + 1U];
    uint8_t status;
    if (control_protocol_pack(cmd, json, sizeof(json)) < 0)
        return TRANS_ERROR;
    if (lora_free() == LORA_EBUSY)
        return TRANS_BUSY;
    status = lora_uart_printf("%s\r\n", json);
    if (status == LORA_PRINTF_OK)
        return TRANS_OK;
    return status == LORA_PRINTF_ERR_TRUNCATED ? TRANS_TRUNCATED : TRANS_ERROR;
}

uint8_t transmission_lora_receive_control(control_cmd_t *out_cmd)
{
    uint8_t *frame;
    const char *start;
    size_t len;
    int parsed;

    if (out_cmd == NULL)
        return TRANS_RECV_PARSE_ERROR;
    frame = lora_uart_rx_get_frame();
    if (frame == NULL)
        return TRANS_RECV_NO_DATA;

    /* 裁剪首尾空白并静默丢弃空帧/非 '{' 起始的串口杂波，避免误报 Control error */
    if (!lora_proto_extract_json_frame(frame, lora_uart_rx_get_frame_len(), &start, &len))
    {
        lora_uart_rx_restart();
        return TRANS_RECV_NO_DATA;
    }

    parsed = control_protocol_parse(start, len, out_cmd);
    lora_uart_rx_restart();
    return parsed ? TRANS_RECV_OK : TRANS_RECV_PARSE_ERROR;
}

static uint8_t lora_startup(uint32_t baudrate)
{
    uint8_t ret;

    /* 显示标题 */
    oled_clear(&oled);
    oled_set_pen(&oled, PEN_COLOR_WHITE, 1);      /* 设置白画笔 */
    oled_set_brush(&oled, PEN_COLOR_TRANSPARENT); /* 透明画刷 */
    oled_set_cursor(&oled, 0, 25);
    oled_draw_string(&oled, "*******************");
    oled_set_cursor(&oled, 0, 40);
    oled_draw_string(&oled, "<<<<   LoRa   >>>>");
    oled_set_cursor(&oled, 0, 55);
    oled_draw_string(&oled, "*******************");
    oled_send_buffer(&oled); // 立即显示
    delay_ms(500);           // 保留必要延时

    oled_clear(&oled);
    /* 1. 硬件初始化 */
    ret = lora_init(baudrate);
    if (ret != LORA_EOK)
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 25);
        oled_draw_string(&oled, "LoRa err!");
        oled_send_buffer(&oled);
        led0_toggle(); // 错误指示

        return ret;
    }

    /* 2. 下发 LoRa 运行参数配置（集中定义于 app_config.h） */
    {
        const lora_config_t cfg = {
            .addr = APP_LORA_ADDR,
            .wlrate = APP_LORA_WLRATE,
            .channel = APP_LORA_CHANNEL,
            .tpower = APP_LORA_TPOWER,
            .workmode = APP_LORA_WORKMODE,
            .tmode = APP_LORA_TMODE,
            .wltime = APP_LORA_WLTIME,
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
        return ret;
    }
    else
    {
        oled_clear(&oled);
        oled_set_cursor(&oled, 30, 40);
        oled_draw_string(&oled, "LoRa ok!");
        oled_send_buffer(&oled);
        delay_ms(500); // 让用户看到成功信息
    }

    transmission_lora_flush_rx();
    return LORA_EOK;
}
