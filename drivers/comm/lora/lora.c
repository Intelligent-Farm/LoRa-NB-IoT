/**
 * @file    lora.c
 * @brief   亿佰特 E22-T 系列 LoRa 模块硬件控制、AT 配置与定点发送驱动实现
 * @note    AT 指令序列化与响应解析已解耦至 lora_protocol.c；配置模式固定 9600 8N1。
 */
#include "lora.h"
#include "iwdg.h"

/** @brief 传输模式（模式 0）下运行的串口波特率，由 lora_init() 或 lora_apply_config() 更新 */
static uint32_t s_work_baudrate = 115200UL;

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief  初始化 E22-T 模块 AUX（上拉输入，严禁下拉防误进升级模式）与 M1（推挽输出，默认拉低）引脚
 */
static void lora_hw_init(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    LORA_AUX_GPIO_CLK_ENABLE();
    LORA_M1_GPIO_CLK_ENABLE();

    /* AUX 引脚：上拉输入（E22-T 上电期间严禁被外部拉低，高电平表示空闲） */
    gpio_init_struct.GPIO_Pin = LORA_AUX_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_IPU;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LORA_AUX_GPIO_PORT, &gpio_init_struct);

    /* M1 引脚：推挽输出，初始低电平（配合 M0=GND 进入模式 0 传输模式） */
    gpio_init_struct.GPIO_Pin = LORA_M1_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LORA_M1_GPIO_PORT, &gpio_init_struct);

    LORA_M1(0);
}

/**
 * @brief  带超时等待 E22-T AUX 引脚拉高进入空闲态（等待期间持续喂狗）
 * @param[in] timeout_ms 最大等待毫秒数
 */
static void lora_wait_aux_idle(uint32_t timeout_ms)
{
    while (timeout_ms > 0U && lora_free() != LORA_EOK)
    {
        delay_ms(1);
        iwdg_feed();
        timeout_ms--;
    }
}

/**
 * @brief  执行已由协议层构建完成的 E22-T AT 指令并等待指定成功应答
 * @param[in] build_len 协议层构建函数返回值（`< 0` 表示参数错误）
 * @param[in] cmd       已构建的 AT 指令字符串
 * @param[in] ack       期望匹配的成功应答子串（支持 `'|'` 多选一）
 * @retval LORA_EOK    执行成功
 * @retval LORA_EINVAL 参数非法
 * @retval LORA_ERROR  发送或应答失败
 */
static uint8_t lora_exec_built_cmd(int build_len, const char *cmd, const char *ack)
{
    if (build_len < 0)
    {
        return LORA_EINVAL;
    }

    return (lora_send_at_cmd(cmd, ack, LORA_AT_TIMEOUT) == LORA_EOK)
               ? LORA_EOK
               : LORA_ERROR;
}

/* ==================== 基础控制接口 ==================== */

uint8_t lora_init(uint32_t baudrate)
{
    uint8_t ret;

    s_work_baudrate = (baudrate != 0UL) ? baudrate : 115200UL;
    lora_hw_init();

    /* 手册 5.2.1：模块上电启动典型耗时 16 ms，预留 30 ms 并等待 AUX 拉高 */
    delay_ms(30);
    iwdg_feed();
    lora_wait_aux_idle(100U);

    lora_enter_config();
    ret = lora_at_test();
    lora_exit_config();

    return (ret == LORA_EOK) ? LORA_EOK : LORA_ERROR;
}

void lora_enter_config(void)
{
    /* 手册 5.2.4：模式切换前等待空闲，拉高 M1 后耗时 9~11 ms，配置模式固定 9600 8N1 */
    lora_wait_aux_idle(50U);
    LORA_M1(1);
    delay_ms(20);
    iwdg_feed();
    lora_wait_aux_idle(200U);
    lora_uart_init(LORA_CONFIG_BAUDRATE);
    delay_ms(5);
    lora_uart_rx_restart();
}

void lora_exit_config(void)
{
    /* 退出配置模式（M1=0, M0=0）后模块会按新参数重配射频与串口，等待 AUX 拉高再切回运行波特率 */
    lora_wait_aux_idle(50U);
    LORA_M1(0);
    delay_ms(20);
    iwdg_feed();
    lora_wait_aux_idle(200U);
    lora_uart_init(s_work_baudrate);
    delay_ms(5);
    lora_uart_rx_restart();
}

uint8_t lora_free(void)
{
    /* E22-T：AUX 高电平（1）为空闲，低电平（0）为忙 */
    return (LORA_AUX() != 0U) ? LORA_EOK : LORA_EBUSY;
}

uint8_t lora_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout)
{
    uint8_t *frame;
    lora_resp_status_t status;

    if (cmd == NULL || (ack != NULL && ack[0] == '\0'))
    {
        return LORA_EINVAL;
    }

    lora_uart_rx_restart();
    /* E22-T 手册第 7 章：不追加 \r\n 可同时兼容 <=7453-0-20 与 >=7453-0-21 全版本固件 */
    lora_uart_printf("%s", cmd);

    if (ack == NULL || timeout == 0U)
    {
        return LORA_EOK;
    }

    while (timeout > 0U)
    {
        frame = lora_uart_rx_get_frame();
        if (frame != NULL)
        {
            status = lora_proto_parse_ack((const char *)frame, ack);
            lora_uart_rx_restart();
            if (status == LORA_RESP_MATCH)
            {
                return LORA_EOK;
            }
            if (status == LORA_RESP_ERROR)
            {
                return LORA_ERROR;
            }
        }
        timeout--;
        iwdg_feed();
        delay_ms(1);
    }

    return LORA_ETIMEOUT;
}

uint8_t lora_at_test(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    uint8_t i;

    if (lora_proto_build_devtype_query(cmd, sizeof(cmd)) < 0)
    {
        return LORA_ERROR;
    }

    for (i = 0U; i < 5U; i++)
    {
        if (lora_send_at_cmd(cmd, "DEVTYPE=", LORA_AT_TIMEOUT) == LORA_EOK)
        {
            return LORA_EOK;
        }
    }

    return LORA_ERROR;
}

uint8_t lora_send_directed(uint16_t dst_addr, uint8_t dst_channel,
                           const uint8_t *payload, uint16_t payload_len)
{
    static uint8_t s_directed_packet[260U];
    uint16_t copy_len;
    uint8_t truncated = 0U;

    if (payload == NULL || payload_len == 0U ||
        !lora_proto_build_directed_header(dst_addr, dst_channel, s_directed_packet))
    {
        return LORA_PRINTF_ERR_FORMAT;
    }

    copy_len = payload_len;
    if (copy_len > (uint16_t)(sizeof(s_directed_packet) - LORA_DIRECTED_HDR_LEN))
    {
        copy_len = (uint16_t)(sizeof(s_directed_packet) - LORA_DIRECTED_HDR_LEN);
        truncated = 1U;
    }

    memcpy(&s_directed_packet[LORA_DIRECTED_HDR_LEN], payload, copy_len);
    if (lora_uart_send_bytes(s_directed_packet,
                             (uint16_t)(LORA_DIRECTED_HDR_LEN + copy_len)) != LORA_PRINTF_OK)
    {
        return LORA_PRINTF_ERR_TRUNCATED;
    }

    return truncated ? LORA_PRINTF_ERR_TRUNCATED : LORA_PRINTF_OK;
}

/* ==================== 参数配置接口 ==================== */

uint8_t lora_sw_reset(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    uint8_t ret = lora_exec_built_cmd(lora_proto_build_sw_reset(cmd, sizeof(cmd)), cmd, "=OK");
    if (ret == LORA_EOK)
    {
        delay_ms(40);
        iwdg_feed();
        lora_wait_aux_idle(100U);
    }
    return ret;
}

uint8_t lora_default(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    uint8_t ret = lora_exec_built_cmd(lora_proto_build_default(cmd, sizeof(cmd)), cmd, "=OK");
    if (ret == LORA_EOK)
    {
        delay_ms(40);
        iwdg_feed();
        lora_wait_aux_idle(100U);
    }
    return ret;
}

uint8_t lora_addr_config(uint16_t addr)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_addr(addr, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_netid_config(uint8_t netid)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_netid(netid, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_channel_config(uint8_t channel)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_channel(channel, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_rate_config(lora_wlrate_t wlrate)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_rate(wlrate, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_tpower_config(lora_tpower_t tpower)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    /* E22-T 手册 7.1.25：AT+POWER=n 返回 "AT+POWER=n"（兼容返回 "=OK" 的固件） */
    return lora_exec_built_cmd(lora_proto_build_power(tpower, cmd, sizeof(cmd)),
                               cmd, "=OK|AT+POWER=");
}

uint8_t lora_tmode_config(lora_tmode_t tmode)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_trans(tmode, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_packet_config(lora_packet_t packet_len)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_packet(packet_len, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_lbt_config(lora_enable_t enable)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_lbt(enable, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_drssi_config(lora_enable_t enable)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_drssi(enable, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_router_config(lora_enable_t enable)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_router(enable, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_uart_config(lora_uartrate_t baudrate, lora_uartpari_t parity)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_uart(baudrate, parity, cmd, sizeof(cmd)), cmd, "=OK");
}

uint8_t lora_apply_config(const lora_config_t *cfg)
{
    uint8_t ret;
    uint32_t new_bps;

    /* 进入配置模式前先做全量参数校验，避免模块被写入半套配置 */
    if (!lora_proto_validate_config(cfg))
    {
        return LORA_EINVAL;
    }

    lora_enter_config();

    ret = lora_addr_config(cfg->addr);
    if (ret == LORA_EOK)
        ret = lora_netid_config(cfg->netid);
    if (ret == LORA_EOK)
        ret = lora_channel_config(cfg->channel);
    if (ret == LORA_EOK)
        ret = lora_rate_config(cfg->wlrate);
    if (ret == LORA_EOK)
        ret = lora_tpower_config(cfg->tpower);
    if (ret == LORA_EOK)
        ret = lora_tmode_config(cfg->tmode);
    if (ret == LORA_EOK)
        ret = lora_packet_config(cfg->packet_len);
    if (ret == LORA_EOK)
        ret = lora_lbt_config(cfg->lbt);
    if (ret == LORA_EOK)
        ret = lora_drssi_config(cfg->drssi);
    if (ret == LORA_EOK)
        ret = lora_router_config(cfg->router);
    if (ret == LORA_EOK)
        ret = lora_uart_config(cfg->uartrate, cfg->uartpari);

    if (ret == LORA_EOK)
    {
        new_bps = lora_proto_uartrate_to_bps(cfg->uartrate);
        if (new_bps != 0UL)
        {
            s_work_baudrate = new_bps;
        }
    }

    lora_exit_config();
    return ret;
}
