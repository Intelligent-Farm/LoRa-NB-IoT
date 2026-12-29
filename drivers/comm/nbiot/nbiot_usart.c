/**
 * @file    nbiot_usart.c
 * @brief   NB-IoT (USART3 + TIM3) 串口驱动与硬件错误防护/断帧接收实现
 */
#include "nbiot_usart.h"

static TIM_TypeDef *g_tim_handle = NBIOT_TIM_INTERFACE;     /* NB-IoT Timer (TIM3) */
static USART_TypeDef *g_uart_handle = NBIOT_UART_INTERFACE; /* NB-IoT UART (USART3) */

static struct
{
    uint8_t buf[NBIOT_UART_RX_BUF_SIZE];              /* 帧接收缓冲 */
    volatile uint16_t len;                            /* 帧接收长度 */
    volatile uint8_t finsh;                           /* 帧接收完成标志 */
    volatile uint8_t err;                             /* 当前帧硬件错误或溢出标记 */
} g_uart_rx_frame = {0};                              /* NB-IoT UART接收帧缓冲信息结构体 */
static uint8_t g_uart_tx_buf[NBIOT_UART_TX_BUF_SIZE]; /* NB-IoT UART发送缓冲 */

void nbiot_uart_printf(const char *fmt, ...)
{
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = vsnprintf((char *)g_uart_tx_buf, NBIOT_UART_TX_BUF_SIZE, fmt, ap);
    va_end(ap);

    if (len <= 0)
    {
        return;
    }
    if (len >= NBIOT_UART_TX_BUF_SIZE)
    {
        len = NBIOT_UART_TX_BUF_SIZE - 1;
    }

    usart_send_bytes(g_uart_handle, g_uart_tx_buf, (uint16_t)len);
}

void nbiot_uart_rx_restart(void)
{
    __disable_irq();
    TIM_Cmd(g_tim_handle, DISABLE);
    TIM_SetCounter(g_tim_handle, 0);
    TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update);
    g_uart_rx_frame.len = 0U;
    g_uart_rx_frame.finsh = 0U;
    g_uart_rx_frame.err = 0U;
    __enable_irq();
}

uint8_t *nbiot_uart_rx_get_frame(void)
{
    if (g_uart_rx_frame.finsh == 1U)
    {
        g_uart_rx_frame.buf[g_uart_rx_frame.len] = '\0';
        return g_uart_rx_frame.buf;
    }
    else
    {
        return NULL;
    }
}

uint16_t nbiot_uart_rx_get_frame_len(void)
{
    if (g_uart_rx_frame.finsh == 1U)
    {
        return g_uart_rx_frame.len;
    }
    else
    {
        return 0U;
    }
}

uint8_t nbiot_uart_rx_is_receiving(void)
{
    uint8_t receiving;

    __disable_irq();
    receiving = (g_uart_rx_frame.finsh == 0U && g_uart_rx_frame.len > 0U) ? 1U : 0U;
    __enable_irq();
    return receiving;
}

/**
 * @brief  初始化 NB-IoT 断帧定时器底层时钟与 NVIC 中断优先级
 */
static void nbiot_timer_hw_init(void)
{
    /* 使能定时器时钟 */
    NBIOT_TIM_CLK_ENABLE();

    /* 配置定时器中断（抢占优先级由 board_gateway.h 统一规划，低于 USART3） */
    NVIC_InitTypeDef nvic;
    nvic.NVIC_IRQChannel = NBIOT_TIM_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = BOARD_NBIOT_TIM_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = BOARD_NBIOT_TIM_SUB_PRIO;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);
}

/**
 * @brief  配置 NB-IoT 断帧超时定时器时基（20 ms 断帧超时）并使能更新中断
 */
void nbiot_timer_init(void)
{
    /* 底层 MSP（时钟、中断） */
    nbiot_timer_hw_init();

    /* 定时器时基配置：72MHz / 7200 = 10kHz，计满 200 得 20ms 断帧超时 */
    TIM_TimeBaseInitTypeDef tim;
    TIM_TimeBaseStructInit(&tim);
    tim.TIM_Prescaler = NBIOT_TIM_PRESCALER - 1;
    tim.TIM_CounterMode = TIM_CounterMode_Up;
    tim.TIM_Period = 200 - 1;
    tim.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(g_tim_handle, &tim);

    /* 使能更新中断（默认不启动，在收到首字节时开启） */
    TIM_ITConfig(g_tim_handle, TIM_IT_Update, ENABLE);
}

void nbiot_uart_init(uint32_t baudrate)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    /* 使能 USART3 与 GPIOB 时钟并复位串口 */
    NBIOT_UART_CLK_ENABLE();
    NBIOT_UART_TX_GPIO_CLK_ENABLE();
    NBIOT_UART_RX_GPIO_CLK_ENABLE();
    NBIOT_UART_DEINIT();

    /* TX 引脚 (PB10)：复用推挽输出 */
    gpio.GPIO_Pin = NBIOT_UART_TX_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(NBIOT_UART_TX_GPIO_PORT, &gpio);

    /* RX 引脚 (PB11)：上拉输入（空闲保持高电平，抑制模块复位或悬空毛刺） */
    gpio.GPIO_Pin = NBIOT_UART_RX_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(NBIOT_UART_RX_GPIO_PORT, &gpio);

    /* USART3 配置：8N1 无流控 */
    USART_StructInit(&usart);
    usart.USART_BaudRate = baudrate;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_Init(g_uart_handle, &usart);

    /* 先初始化断帧定时器并清空接收状态（含初始 UIF），再使能串口接收中断 */
    nbiot_timer_init();
    nbiot_uart_rx_restart();

    /* 使能 RXNE 接收中断 */
    USART_ITConfig(g_uart_handle, USART_IT_RXNE, ENABLE);

    /* 配置串口中断优先级（来源：board_gateway.h） */
    nvic.NVIC_IRQChannel = NBIOT_UART_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = BOARD_NBIOT_UART_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = BOARD_NBIOT_UART_SUB_PRIO;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    /* 最后使能 USART3 并清除上电残留 TC 标志 */
    USART_Cmd(g_uart_handle, ENABLE);
    USART_ClearFlag(g_uart_handle, USART_FLAG_TC);
}

/**
 * @brief  NB-IoT 串口中断服务函数（处理 RXNE 并在 ORE/NE/FE/PE 硬件错误时作废受损帧）
 */
void NBIOT_UART_IRQHandler(void)
{
    uint16_t sr = g_uart_handle->SR;
    uint8_t tmp;

    /* STM32F10x 的 ORE/NE/FE/PE 标志需通过“先读 SR 再读 DR”清除，并丢弃错误字节 */
    if ((sr & (USART_FLAG_ORE | USART_FLAG_NE | USART_FLAG_FE | USART_FLAG_PE)) != 0U)
    {
        tmp = (uint8_t)USART_ReceiveData(g_uart_handle);
        (void)tmp;

        if (g_uart_rx_frame.finsh == 0U && g_uart_rx_frame.len > 0U)
        {
            /* 帧中途出现硬件错误：作废当前帧，刷新超时等待本帧结束后自动复位 */
            g_uart_rx_frame.err = 1U;
            TIM_SetCounter(g_tim_handle, 0);
            TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update);
        }
        return;
    }

    if ((sr & USART_FLAG_RXNE) != 0U)
    {
        tmp = (uint8_t)USART_ReceiveData(g_uart_handle);

        /* 上一帧尚未被主循环消费时不再追加写入，防止覆盖正在解析的 AT/URC 帧 */
        if (g_uart_rx_frame.finsh == 0U)
        {
            if (g_uart_rx_frame.err != 0U)
            {
                /* 当前帧已标记作废，丢弃后续字节并持续推迟超时直到线路空闲 */
                TIM_SetCounter(g_tim_handle, 0);
                TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update);
            }
            else if (g_uart_rx_frame.len < NBIOT_UART_RX_BUF_SIZE - 1U)
            {
                TIM_SetCounter(g_tim_handle, 0); /* 重置定时器并清除边界 UIF 竞态 */
                TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update);
                if (g_uart_rx_frame.len == 0U)
                {
                    TIM_Cmd(g_tim_handle, ENABLE); /* 收到首字节开启定时器 */
                }
                g_uart_rx_frame.buf[g_uart_rx_frame.len] = tmp;
                g_uart_rx_frame.len++;
            }
            else
            {
                /* 缓冲溢出：作废当前帧并等待线路空闲后复位 */
                g_uart_rx_frame.err = 1U;
                TIM_SetCounter(g_tim_handle, 0);
                TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update);
            }
        }
    }
}

/**
 * @brief  NB-IoT 断帧超时定时器中断服务函数（20 ms 无新字节时标记一帧接收完成）
 */
void NBIOT_TIM_IRQHandler(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (TIM_GetITStatus(g_tim_handle, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(g_tim_handle, TIM_IT_Update); /* 清除更新中断标志 */
        TIM_Cmd(g_tim_handle, DISABLE); /* 停止定时器 */
        if (g_uart_rx_frame.err != 0U)
        {
            /* 硬件出错或溢出的帧直接作废，自动恢复监听下一帧 */
            g_uart_rx_frame.len = 0U;
            g_uart_rx_frame.err = 0U;
        }
        else if (g_uart_rx_frame.len > 0U)
        {
            g_uart_rx_frame.finsh = 1U; /* 仅无硬件错误的非空帧才标记完成 */
        }
    }
    if (primask == 0U)
    {
        __enable_irq();
    }
}
