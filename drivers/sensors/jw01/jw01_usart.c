/**
 * @file    jw01_usart.c
 * @brief   JW01 二氧化碳传感器（USART2 + TIM2）串口中断驱动与硬件错误防护实现
 */
#include "jw01_usart.h"

static TIM_TypeDef *s_tim_handle = JW01_TIM_INTERFACE;
static USART_TypeDef *s_uart_handle = JW01_UART_INTERFACE;

/* JW01 串口接收帧缓冲信息结构体（分离 volatile 字段避免位域 RMW 竞态） */
static struct
{
    uint8_t buf[JW01_UART_RX_BUF_SIZE]; /* 接收帧缓冲区 */
    volatile uint16_t len;              /* 当前已接收字节数 */
    volatile uint8_t finsh;             /* 帧接收完成标志 */
    volatile uint8_t err;               /* 当前帧硬件错误或溢出标记 */
} s_uart_rx_frame = {0};

/* JW01 后台最新有效帧缓存（由 TIM2 断帧中断校验并更新） */
static volatile uint16_t s_latest_ppm = 0U;
static volatile uint32_t s_latest_tick_ms = 0U;
static volatile uint8_t s_latest_valid = 0U;

/**
 * @brief   原子读取后台缓存的最新有效 CO2 浓度与接收时刻
 * @param   ppm     : 输出最新 CO2 浓度（ppm）
 * @param   tick_ms : 输出该帧接收时刻（get_ms() 毫秒值）
 * @retval  1 : 已有有效缓存
 *          0 : 尚未收到任何有效帧
 */
uint8_t jw01_uart_get_latest_ppm(uint16_t *ppm, uint32_t *tick_ms)
{
    uint8_t valid;
    uint16_t val;
    uint32_t ts;

    __disable_irq();
    valid = s_latest_valid;
    val = s_latest_ppm;
    ts = s_latest_tick_ms;
    __enable_irq();

    if (!valid)
    {
        return 0U;
    }

    if (ppm != NULL)
    {
        *ppm = val;
    }
    if (tick_ms != NULL)
    {
        *tick_ms = ts;
    }
    return 1U;
}

/**
 * @brief   原子重置 JW01 串口接收状态机（关中断清零缓冲与断帧定时器）
 * @param   无
 * @retval  无
 */
void jw01_uart_rx_restart(void)
{
    __disable_irq();
    TIM_Cmd(s_tim_handle, DISABLE);
    TIM_SetCounter(s_tim_handle, 0);
    TIM_ClearITPendingBit(s_tim_handle, TIM_IT_Update);
    s_uart_rx_frame.len = 0U;
    s_uart_rx_frame.finsh = 0U;
    s_uart_rx_frame.err = 0U;
    __enable_irq();
}

/**
 * @brief   获取接收到的完整 JW01 原始数据帧
 * @param   无
 * @retval  NULL : 尚未接收到完整帧
 *          其他 : 指向接收缓冲区的指针（末尾自动追加 '\0'）
 */
uint8_t *jw01_uart_rx_get_frame(void)
{
    if (s_uart_rx_frame.finsh == 1U)
    {
        s_uart_rx_frame.buf[s_uart_rx_frame.len] = '\0';
        return s_uart_rx_frame.buf;
    }
    return NULL;
}

/**
 * @brief   获取当前接收到的完整 JW01 原始帧长度
 * @param   无
 * @retval  0    : 尚未接收到完整帧
 *          其他 : 完整帧的实际字节数
 */
uint16_t jw01_uart_rx_get_frame_len(void)
{
    if (s_uart_rx_frame.finsh == 1U)
    {
        return s_uart_rx_frame.len;
    }
    return 0U;
}

/**
 * @brief   JW01 断帧超时定时器底层时钟与 NVIC 初始化
 * @param   无
 * @retval  无
 */
static void jw01_timer_msp_init(void)
{
    NVIC_InitTypeDef nvic;

    JW01_TIM_CLK_ENABLE();

    /* 定时器抢占优先级低于 USART2，避免打断单字节接收 */
    nvic.NVIC_IRQChannel = JW01_TIM_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = BOARD_JW01_TIM_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = BOARD_JW01_TIM_SUB_PRIO;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);
}

/**
 * @brief   JW01 超时定时器时基配置（10ms 断帧超时）
 * @param   无
 * @retval  无
 */
static void jw01_timer_init(void)
{
    TIM_TimeBaseInitTypeDef tim;

    jw01_timer_msp_init();

    TIM_TimeBaseStructInit(&tim);
    tim.TIM_Prescaler = JW01_TIM_PRESCALER - 1U;
    tim.TIM_CounterMode = TIM_CounterMode_Up;
    tim.TIM_Period = 100U - 1U; /* 72MHz / 7200 = 10kHz，计满 100 得 10ms */
    tim.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(s_tim_handle, &tim);

    TIM_ITConfig(s_tim_handle, TIM_IT_Update, ENABLE);
}

/**
 * @brief   JW01 传感器专用串口（USART2）及相关引脚初始化
 * @param   baudrate : 串口通信波特率（JW01 默认 9600）
 * @retval  无
 */
void jw01_uart_init(uint32_t baudrate)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    /* 使能时钟并复位 USART2 */
    JW01_UART_CLK_ENABLE();
    JW01_UART_TX_GPIO_CLK_ENABLE();
    JW01_UART_RX_GPIO_CLK_ENABLE();
    JW01_UART_DEINIT();

    /* TX 引脚：复用推挽输出 */
    gpio.GPIO_Pin = JW01_UART_TX_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(JW01_UART_TX_GPIO_PORT, &gpio);

    /* RX 引脚：上拉输入（空闲保持高电平，抑制悬空与瞬态毛刺） */
    gpio.GPIO_Pin = JW01_UART_RX_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(JW01_UART_RX_GPIO_PORT, &gpio);

    /* USART 配置：8N1 无流控 */
    USART_StructInit(&usart);
    usart.USART_BaudRate = baudrate;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_Init(s_uart_handle, &usart);

    /* 先初始化断帧定时器并清空接收状态与缓存，再使能串口接收中断 */
    jw01_timer_init();
    jw01_uart_rx_restart();

    __disable_irq();
    s_latest_valid = 0U;
    s_latest_ppm = 0U;
    s_latest_tick_ms = 0U;
    __enable_irq();

    USART_ITConfig(s_uart_handle, USART_IT_RXNE, ENABLE);

    nvic.NVIC_IRQChannel = JW01_UART_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = BOARD_JW01_UART_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = BOARD_JW01_UART_SUB_PRIO;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(s_uart_handle, ENABLE);
    USART_ClearFlag(s_uart_handle, USART_FLAG_TC);
}

/**
 * @brief   JW01 传感器串口中断服务函数（过滤 ORE/NE/FE/PE 硬件错误）
 * @param   无
 * @retval  无
 */
void JW01_UART_IRQHandler(void)
{
    uint16_t sr = s_uart_handle->SR;
    uint8_t tmp;

    /* STM32F10x 的 ORE/NE/FE/PE 标志需通过“先读 SR 再读 DR”清除，并作废当前受损帧 */
    if ((sr & (USART_FLAG_ORE | USART_FLAG_NE | USART_FLAG_FE | USART_FLAG_PE)) != 0U)
    {
        tmp = (uint8_t)USART_ReceiveData(s_uart_handle);
        (void)tmp;

        if (s_uart_rx_frame.len > 0U)
        {
            s_uart_rx_frame.err = 1U;
            TIM_SetCounter(s_tim_handle, 0);
        }
        return;
    }

    if ((sr & USART_FLAG_RXNE) != 0U)
    {
        tmp = (uint8_t)USART_ReceiveData(s_uart_handle);

        if (s_uart_rx_frame.err != 0U)
        {
            /* 当前帧已标记受损，丢弃后续字节并持续推迟超时直到线路空闲 */
            TIM_SetCounter(s_tim_handle, 0);
        }
        else if (s_uart_rx_frame.len < JW01_UART_RX_BUF_SIZE - 1U)
        {
            TIM_SetCounter(s_tim_handle, 0);
            if (s_uart_rx_frame.len == 0U)
            {
                TIM_Cmd(s_tim_handle, ENABLE);
            }
            s_uart_rx_frame.buf[s_uart_rx_frame.len] = tmp;
            s_uart_rx_frame.len++;
        }
        else
        {
            /* 缓冲溢出：作废当前帧并等待线路空闲后复位 */
            s_uart_rx_frame.err = 1U;
            TIM_SetCounter(s_tim_handle, 0);
        }
    }
}

/**
 * @brief   JW01 超时断帧定时器中断服务函数（校验 6 字节帧并刷新后台有效缓存）
 * @param   无
 * @retval  无
 */
void JW01_TIM_IRQHandler(void)
{
    if (TIM_GetITStatus(s_tim_handle, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(s_tim_handle, TIM_IT_Update);

        __disable_irq();
        TIM_Cmd(s_tim_handle, DISABLE);

        /* 仅当无硬件错误/溢出、至少 6 字节、帧头 0x2C 且累加和匹配时更新有效缓存 */
        if (s_uart_rx_frame.err == 0U && s_uart_rx_frame.len >= 6U &&
            s_uart_rx_frame.buf[0] == 0x2CU)
        {
            uint8_t sum = (uint8_t)(s_uart_rx_frame.buf[0] + s_uart_rx_frame.buf[1] +
                                    s_uart_rx_frame.buf[2] + s_uart_rx_frame.buf[3] +
                                    s_uart_rx_frame.buf[4]);
            if (sum == s_uart_rx_frame.buf[5])
            {
                s_latest_ppm = (uint16_t)(((uint16_t)s_uart_rx_frame.buf[1] << 8) |
                                          s_uart_rx_frame.buf[2]);
                s_latest_tick_ms = get_ms();
                s_latest_valid = 1U;
            }
        }

        /* 立即复位接收缓冲以持续监听下一帧 */
        s_uart_rx_frame.len = 0U;
        s_uart_rx_frame.finsh = 0U;
        s_uart_rx_frame.err = 0U;
        __enable_irq();
    }
}
