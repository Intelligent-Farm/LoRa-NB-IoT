/**
 * @file    lora.c
 * @brief   ATK-LORA-01 模块硬件控制与 AT 传输驱动实现
 * @note    AT 指令序列化与响应解析已解耦至 lora_protocol.c
 */
#include "lora.h"
#include "iwdg.h"

/* ==================== 内部辅助函数 ==================== */

/**
 * @brief   LoRa 模块硬件初始化（配置 MD0、AUX 引脚）
 * @param   无
 * @retval  无
 */
static void lora_hw_init(void)
{
    GPIO_InitTypeDef gpio_init_struct;

    LORA_AUX_GPIO_CLK_ENABLE();
    LORA_MD0_GPIO_CLK_ENABLE();

    /* AUX 引脚：上拉输入 */
    gpio_init_struct.GPIO_Pin = LORA_AUX_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_IPU;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LORA_AUX_GPIO_PORT, &gpio_init_struct);

    /* MD0 引脚：推挽输出，初始低电平（通信模式） */
    gpio_init_struct.GPIO_Pin = LORA_MD0_GPIO_PIN;
    gpio_init_struct.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio_init_struct.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LORA_MD0_GPIO_PORT, &gpio_init_struct);

    LORA_MD0(0);
}

/**
 * @brief   执行已由协议层构建完成的 AT 指令并等待 "OK" 应答
 * @param   build_len - 协议层构建函数返回值（< 0 表示参数错误）
 * @param   cmd       - 已构建的 AT 指令字符串
 * @retval  LORA_EOK    - 执行成功
 *          LORA_EINVAL - 参数非法
 *          LORA_ERROR  - 发送/应答失败
 */
static uint8_t lora_exec_built_cmd(int build_len, const char *cmd)
{
    if (build_len < 0)
    {
        return LORA_EINVAL;
    }

    return (lora_send_at_cmd(cmd, "OK", LORA_AT_TIMEOUT) == LORA_EOK)
               ? LORA_EOK
               : LORA_ERROR;
}

/* ==================== 基础控制接口 ==================== */

/**
 * @brief   LoRa 模块初始化
 * @param   baudrate - LoRa 模块 UART 通讯波特率
 * @retval  LORA_EOK   - 初始化成功
 *          LORA_ERROR - 初始化失败
 */
uint8_t lora_init(uint32_t baudrate)
{
    uint8_t ret;

    lora_hw_init();
    lora_uart_init(baudrate);

    lora_enter_config();
    ret = lora_at_test();
    lora_exit_config();

    return (ret == LORA_EOK) ? LORA_EOK : LORA_ERROR;
}

/**
 * @brief   LoRa 模块进入配置模式（MD0 拉高）
 * @param   无
 * @retval  无
 */
void lora_enter_config(void)
{
    LORA_MD0(1);
}

/**
 * @brief   LoRa 模块退出配置模式（MD0 拉低）
 * @param   无
 * @retval  无
 */
void lora_exit_config(void)
{
    LORA_MD0(0);
}

/**
 * @brief   判断 LoRa 模块是否空闲（AUX 低电平表示空闲）
 * @param   无
 * @retval  LORA_EOK   - 模块空闲
 *          LORA_EBUSY - 模块忙
 */
uint8_t lora_free(void)
{
    return (LORA_AUX() != 0) ? LORA_EBUSY : LORA_EOK;
}

/**
 * @brief   向 LoRa 模块发送 AT 指令并等待应答
 * @param   cmd     - 待发送的 AT 指令
 * @param   ack     - 期望等待的响应子串（NULL 表示不等待）
 * @param   timeout - 等待超时时间（ms）
 * @retval  LORA_EOK      - 匹配期望应答
 *          LORA_ERROR    - 收到模块 ERROR 应答或参数非法
 *          LORA_ETIMEOUT - 等待应答超时
 */
uint8_t lora_send_at_cmd(const char *cmd, const char *ack, uint32_t timeout)
{
    uint8_t *frame;
    lora_resp_status_t status;

    if (cmd == NULL || (ack != NULL && ack[0] == '\0'))
    {
        return LORA_EINVAL;
    }

    lora_uart_rx_restart();
    lora_uart_printf("%s\r\n", cmd);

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

/**
 * @brief   LoRa 模块 AT 指令连通性测试（最多重试 10 次）
 * @param   无
 * @retval  LORA_EOK   - 测试成功
 *          LORA_ERROR - 测试失败
 */
uint8_t lora_at_test(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    uint8_t i;

    if (lora_proto_build_at_test(cmd, sizeof(cmd)) < 0)
    {
        return LORA_ERROR;
    }

    for (i = 0U; i < 10U; i++)
    {
        if (lora_send_at_cmd(cmd, "OK", LORA_AT_TIMEOUT) == LORA_EOK)
        {
            return LORA_EOK;
        }
    }

    return LORA_ERROR;
}

/* ==================== 参数配置接口 ==================== */

/**
 * @brief   LoRa 模块指令回显配置
 * @param   enable - LORA_DISABLE / LORA_ENABLE
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_echo_config(lora_enable_t enable)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_echo(enable, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块软件复位
 * @param   无
 * @retval  LORA_EOK / LORA_ERROR
 */
uint8_t lora_sw_reset(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_sw_reset(cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块参数保存配置
 * @param   enable - LORA_DISABLE / LORA_ENABLE
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_flash_config(lora_enable_t enable)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_flash(enable, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块恢复出厂配置
 * @param   无
 * @retval  LORA_EOK / LORA_ERROR
 */
uint8_t lora_default(void)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_default(cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块设备地址配置
 * @param   addr - 16 位设备地址
 * @retval  LORA_EOK / LORA_ERROR
 */
uint8_t lora_addr_config(uint16_t addr)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_addr(addr, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块发射功率配置
 * @param   tpower - 发射功率枚举
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_tpower_config(lora_tpower_t tpower)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_tpower(tpower, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块工作模式配置
 * @param   workmode - 工作模式枚举
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_workmode_config(lora_workmode_t workmode)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_workmode(workmode, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块发送模式配置
 * @param   tmode - 发送模式枚举
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_tmode_config(lora_tmode_t tmode)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_tmode(tmode, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块空中速率和信道配置
 * @param   wlrate  - 空中速率枚举
 * @param   channel - 信道（0~31）
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_wlrate_channel_config(lora_wlrate_t wlrate, uint8_t channel)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(
        lora_proto_build_wlrate_channel(wlrate, channel, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块休眠时间配置
 * @param   wltime - 休眠时间枚举
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_wltime_config(lora_wltime_t wltime)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_wltime(wltime, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   LoRa 模块串口参数配置
 * @param   baudrate - 波特率枚举
 * @param   parity   - 校验位枚举
 * @retval  LORA_EOK / LORA_ERROR / LORA_EINVAL
 */
uint8_t lora_uart_config(lora_uartrate_t baudrate, lora_uartpari_t parity)
{
    char cmd[LORA_AT_CMD_MAX_LEN];
    return lora_exec_built_cmd(lora_proto_build_uart(baudrate, parity, cmd, sizeof(cmd)), cmd);
}

/**
 * @brief   在配置模式下批量下发完整 LoRa 参数配置
 * @param   cfg - 指向参数配置结构体的指针
 * @retval  LORA_EOK    - 全部参数配置成功
 *          LORA_EINVAL - 配置指针为空或参数非法
 *          LORA_ERROR  - 某项配置下发失败
 */
uint8_t lora_apply_config(const lora_config_t *cfg)
{
    uint8_t ret;

    /* 进入配置模式前先做全量参数校验，避免模块被写入半套配置 */
    if (!lora_proto_validate_config(cfg))
    {
        return LORA_EINVAL;
    }

    lora_enter_config();

    ret = lora_addr_config(cfg->addr);
    if (ret == LORA_EOK)
        ret = lora_wlrate_channel_config(cfg->wlrate, cfg->channel);
    if (ret == LORA_EOK)
        ret = lora_tpower_config(cfg->tpower);
    if (ret == LORA_EOK)
        ret = lora_workmode_config(cfg->workmode);
    if (ret == LORA_EOK)
        ret = lora_tmode_config(cfg->tmode);
    if (ret == LORA_EOK)
        ret = lora_wltime_config(cfg->wltime);
    if (ret == LORA_EOK)
        ret = lora_uart_config(cfg->uartrate, cfg->uartpari);

    lora_exit_config();
    return ret;
}
