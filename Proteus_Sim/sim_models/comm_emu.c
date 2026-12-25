/**
 * @file    comm_emu.c
 * @brief   Proteus 8 虚拟通信协议仿真器（ATK-LORA-01 + GA7 NB-IoT / MQTT）
 * @note    支持三种编译模式（运行于 8MHz HSI 内部时钟，低仿真 CPU 占用）：
 *          - EMU_MODE_SENDER_ONLY   : 采集节点独立仿真（LoRa AT/透传监控 + 风扇控制注入）
 *          - EMU_MODE_RECEIVER_ONLY : 网关节点独立仿真（虚拟 LoRa 传感器包 + 完整 GA7 NB-IoT MQTT 应答 + 云端控制注入）
 *          - EMU_MODE_FULL_BRIDGE   : 双机全链路联调（节点 LoRa <-> 网关 LoRa 双向透明桥 + 完整 GA7 NB-IoT MQTT 应答 + 云端控制注入）
 */
#include "stm32f10x.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if !defined(EMU_MODE_SENDER_ONLY) && !defined(EMU_MODE_RECEIVER_ONLY) && !defined(EMU_MODE_FULL_BRIDGE)
#define EMU_MODE_FULL_BRIDGE
#endif

uint32_t SystemCoreClock = 32000000U;

void SystemInit(void)
{
    RCC->CR |= (uint32_t)0x00000001U; /* HSION */
    RCC->CFGR &= (uint32_t)0xF0FF0000U;
    RCC->CR &= (uint32_t)0xFEF6FFFFU;
    RCC->CR &= (uint32_t)0xFFFBFFFFU;
    RCC->CFGR &= (uint32_t)0xFF80FFFFU;
    RCC->CIR = 0x009F0000U;

    /* HSI/2 (4MHz) * 8 = 32MHz，供 115200bps 零丢字中断接收 */
    FLASH->ACR |= FLASH_ACR_PRFTBE;
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_1;
    RCC->CFGR |= RCC_CFGR_PLLMULL8; /* PLLSRC=0 (HSI/2), PLLMUL=8 -> 32MHz */
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0U) {}
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}

    SCB->VTOR = FLASH_BASE;
    SystemCoreClock = 32000000U;
}

static volatile uint32_t g_ms = 0;

void SysTick_Handler(void)
{
    g_ms++;
}

/* ── 简单环形缓冲区 ── */
#define RB_SIZE 512U

typedef struct {
    volatile uint8_t  buf[RB_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} ringbuf_t;

static ringbuf_t g_rb1, g_rb2, g_rb3;

static inline void rb_push(ringbuf_t *rb, uint8_t b)
{
    uint16_t next = (uint16_t)((rb->head + 1U) % RB_SIZE);
    if (next != rb->tail)
    {
        rb->buf[rb->head] = b;
        rb->head = next;
    }
}

static inline int rb_pop(ringbuf_t *rb, uint8_t *out)
{
    if (rb->head == rb->tail) return 0;
    *out = rb->buf[rb->tail];
    rb->tail = (uint16_t)((rb->tail + 1U) % RB_SIZE);
    return 1;
}

void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE))
        rb_push(&g_rb1, (uint8_t)(USART1->DR & 0xFFU));
}

void USART2_IRQHandler(void)
{
    uint32_t sr = USART2->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE))
        rb_push(&g_rb2, (uint8_t)(USART2->DR & 0xFFU));
}

void USART3_IRQHandler(void)
{
    uint32_t sr = USART3->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE))
        rb_push(&g_rb3, (uint8_t)(USART3->DR & 0xFFU));
}

static void uart_send_byte(USART_TypeDef *U, uint8_t b)
{
    while (USART_GetFlagStatus(U, USART_FLAG_TXE) == RESET) {}
    USART_SendData(U, b);
}

static void uart_send_str(USART_TypeDef *U, const char *s)
{
    while (*s)
    {
        uart_send_byte(U, (uint8_t)*s++);
    }
}

static void uart_init_common(USART_TypeDef *U, uint32_t baud)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;
    IRQn_Type irqn;

    if (U == USART1)
    {
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);
        gpio.GPIO_Pin = GPIO_Pin_9; gpio.GPIO_Mode = GPIO_Mode_AF_PP; gpio.GPIO_Speed = GPIO_Speed_50MHz;
        GPIO_Init(GPIOA, &gpio);
        gpio.GPIO_Pin = GPIO_Pin_10; gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
        GPIO_Init(GPIOA, &gpio);
        irqn = USART1_IRQn;
    }
    else if (U == USART2)
    {
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
        gpio.GPIO_Pin = GPIO_Pin_2; gpio.GPIO_Mode = GPIO_Mode_AF_PP; gpio.GPIO_Speed = GPIO_Speed_50MHz;
        GPIO_Init(GPIOA, &gpio);
        gpio.GPIO_Pin = GPIO_Pin_3; gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
        GPIO_Init(GPIOA, &gpio);
        irqn = USART2_IRQn;
    }
    else
    {
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
        gpio.GPIO_Pin = GPIO_Pin_10; gpio.GPIO_Mode = GPIO_Mode_AF_PP; gpio.GPIO_Speed = GPIO_Speed_50MHz;
        GPIO_Init(GPIOB, &gpio);
        gpio.GPIO_Pin = GPIO_Pin_11; gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
        GPIO_Init(GPIOB, &gpio);
        irqn = USART3_IRQn;
    }

    USART_StructInit(&usart);
    usart.USART_BaudRate = baud;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(U, &usart);
    USART_ITConfig(U, USART_IT_RXNE, ENABLE);
    USART_Cmd(U, ENABLE);

    nvic.NVIC_IRQChannel = irqn;
    nvic.NVIC_IRQChannelPreemptionPriority = 0;
    nvic.NVIC_IRQChannelSubPriority = 0;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);
}

/* ── 行缓冲器（用于解析 AT 指令） ── */
typedef struct {
    char     line[512];
    uint16_t len;
} linebuf_t;

static int linebuf_feed(linebuf_t *lb, uint8_t b)
{
    if (b == '\r' || b == '\n')
    {
        if (lb->len > 0U)
        {
            lb->line[lb->len] = '\0';
            lb->len = 0U;
            return 1;
        }
        return 0;
    }
    if (lb->len + 1U < sizeof(lb->line))
    {
        lb->line[lb->len++] = (char)b;
    }
    return 0;
}

/* ── 按键边沿检测（PB0=FAN ON, PB1=FAN OFF） ── */
static void buttons_init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC, ENABLE);
    gpio.GPIO_Pin  = GPIO_Pin_0 | GPIO_Pin_1;
    gpio.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_Init(GPIOB, &gpio);

    /* PC13: 仿真指示 LED（低电平点亮） */
    gpio.GPIO_Pin   = GPIO_Pin_13;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOC, &gpio);
    GPIO_SetBits(GPIOC, GPIO_Pin_13);
}

static uint8_t btn_poll(uint8_t idx, GPIO_TypeDef *port, uint16_t pin)
{
    static uint8_t last[4] = {0};
    static uint32_t last_ms[4] = {0};
    uint8_t cur = GPIO_ReadInputDataBit(port, pin);
    uint32_t now = g_ms;
    if (cur && !last[idx] && (now - last_ms[idx] >= 150U))
    {
        last[idx] = 1;
        last_ms[idx] = now;
        return 1;
    }
    if (!cur) last[idx] = 0;
    return 0;
}

/* ── GA7 NB-IoT AT 指令应答状态机 ── */
#if defined(EMU_MODE_RECEIVER_ONLY) || defined(EMU_MODE_FULL_BRIDGE)
static uint8_t g_nb_mqtt_ready = 0;

static void handle_nbiot_at(const char *cmd, USART_TypeDef *nb_uart, USART_TypeDef *log_uart)
{
    char resp[128];

    if (strncmp(cmd, "AT+ECMTOPEN=", 12) == 0)
    {
        uart_send_str(nb_uart, "OK\r\n+ECMTOPEN: 0,0\r\n");
        if (log_uart) uart_send_str(log_uart, "[NB-IoT] MQTT Socket Open OK\r\n");
    }
    else if (strncmp(cmd, "AT+ECMTCONN=", 12) == 0)
    {
        uart_send_str(nb_uart, "OK\r\n+ECMTCONN: 0,0,0\r\n");
        if (log_uart) uart_send_str(log_uart, "[NB-IoT] MQTT Connected\r\n");
    }
    else if (strncmp(cmd, "AT+ECMTSUB=", 11) == 0)
    {
        int sock = 0, mid = 1;
        sscanf(cmd, "AT+ECMTSUB=%d,%d", &sock, &mid);
        snprintf(resp, sizeof(resp), "OK\r\n+ECMTSUB: %d,%d,0,1\r\n", sock, mid);
        uart_send_str(nb_uart, resp);
        g_nb_mqtt_ready = 1;
        if (log_uart) uart_send_str(log_uart, "[NB-IoT] Subscribed farm/control/set\r\n");
    }
    else if (strncmp(cmd, "AT+ECMTPUB=", 11) == 0)
    {
        int sock = 0, mid = 1;
        sscanf(cmd, "AT+ECMTPUB=%d,%d", &sock, &mid);
        snprintf(resp, sizeof(resp), "+ECMTPUB: %d,%d,0\r\nOK\r\n", sock, mid);
        uart_send_str(nb_uart, resp);
        if (log_uart)
        {
            uart_send_str(log_uart, "[MQTT PUB] ");
            uart_send_str(log_uart, cmd);
            uart_send_str(log_uart, "\r\n");
        }
    }
    else if (strncmp(cmd, "AT+CSQ", 6) == 0)
    {
        uart_send_str(nb_uart, "+CSQ: 24,0\r\nOK\r\n");
        if (log_uart) uart_send_str(log_uart, "[NB-IoT] CSQ -> 24,0\r\n");
    }
    else if (strncmp(cmd, "AT+CCLK?", 8) == 0)
    {
        uint32_t sec = (g_ms / 1000U);
        uint32_t hh = (21U + (sec / 3600U)) % 24U;
        uint32_t mm = (30U + ((sec % 3600U) / 60U)) % 60U;
        uint32_t ss = sec % 60U;
        snprintf(resp, sizeof(resp), "+CCLK: \"26/12/13,%02lu:%02lu:%02lu+32\"\r\nOK\r\n",
                 (unsigned long)hh, (unsigned long)mm, (unsigned long)ss);
        uart_send_str(nb_uart, resp);
    }
    else if (strncmp(cmd, "AT+CPIN?", 8) == 0)
    {
        uart_send_str(nb_uart, "+CPIN: READY\r\nOK\r\n");
    }
    else if (strncmp(cmd, "AT+CREG?", 8) == 0)
    {
        uart_send_str(nb_uart, "+CREG: 0,1\r\nOK\r\n");
    }
    else if (strncmp(cmd, "AT", 2) == 0)
    {
        uart_send_str(nb_uart, "OK\r\n");
        if (log_uart)
        {
            uart_send_str(log_uart, "[NB AT] ");
            uart_send_str(log_uart, cmd);
            uart_send_str(log_uart, " -> OK\r\n");
        }
    }
}
#endif

int main(void)
{
    GPIO_InitTypeDef gpio;
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    SysTick_Config(SystemCoreClock / 1000U);
    buttons_init();

#if defined(EMU_MODE_SENDER_ONLY)
    /*
     * 采集节点独立仿真模式：
     * - USART1 (PA9/PA10, 115200) <-> 节点 LoRa UART
     * - PA6 输入 <- 节点 MD0 (PB15), PA7 输出 -> 节点 AUX (PA8, 0=空闲)
     * - USART2 (PA2/PA3, 115200) <-> Virtual Terminal 监视窗口（输入 '1'/'0' 也可控制风扇）
     * - PB0 (BTN_FAN_ON) / PB1 (BTN_FAN_OFF) -> 下发风扇开关控制 JSON
     */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_6; gpio.GPIO_Mode = GPIO_Mode_IPD; GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_7; gpio.GPIO_Mode = GPIO_Mode_Out_PP; gpio.GPIO_Speed = GPIO_Speed_2MHz; GPIO_Init(GPIOA, &gpio);
    GPIO_ResetBits(GPIOA, GPIO_Pin_7); /* AUX = 0 (Ready) */

    uart_init_common(USART1, 115200);
    uart_init_common(USART2, 115200);

    static linebuf_t lb_lora;
    memset(&lb_lora, 0, sizeof(lb_lora));
    uart_send_str(USART2, "=== LoRa Virtual Monitor (Sender Sim) ===\r\n");
    uart_send_str(USART2, "Type '1' = Fan ON, '0' = Fan OFF\r\n");

    while (1)
    {
        uint8_t ch;
        while (rb_pop(&g_rb1, &ch))
        {
            if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6))
            {
                /* MD0 = 1: AT 配置模式 */
                if (linebuf_feed(&lb_lora, ch))
                {
                    if (strncmp(lb_lora.line, "AT", 2) == 0)
                    {
                        uart_send_str(USART1, "OK\r\n");
                        uart_send_str(USART2, "[LoRa AT] ");
                        uart_send_str(USART2, lb_lora.line);
                        uart_send_str(USART2, " -> OK\r\n");
                    }
                }
            }
            else
            {
                /* MD0 = 0: 透明传输模式，直接打印到监视终端 */
                uart_send_byte(USART2, ch);
            }
        }

        uint8_t send_fan = 0; /* 1=ON, 2=OFF */
        while (rb_pop(&g_rb2, &ch))
        {
            if (ch == '1') send_fan = 1;
            else if (ch == '0') send_fan = 2;
        }
        if (btn_poll(0, GPIOB, GPIO_Pin_0)) send_fan = 1;
        if (btn_poll(1, GPIOB, GPIO_Pin_1)) send_fan = 2;

        if (send_fan == 1)
        {
            uart_send_str(USART1, "{\"device\":\"fan\",\"state\":1}\r\n");
            uart_send_str(USART2, "[CTRL -> Node] {\"device\":\"fan\",\"state\":1}\r\n");
        }
        else if (send_fan == 2)
        {
            uart_send_str(USART1, "{\"device\":\"fan\",\"state\":0}\r\n");
            uart_send_str(USART2, "[CTRL -> Node] {\"device\":\"fan\",\"state\":0}\r\n");
        }

        __WFI();
    }

#elif defined(EMU_MODE_RECEIVER_ONLY)
    /*
     * 网关节点独立仿真模式：
     * - USART1 (PA9/PA10, 115200) <-> 网关 LoRa UART (PA6<-MD0, PA7->AUX=0)
     * - USART3 (PB10/PB11, 115200) <-> 网关 NB-IoT UART
     * - USART2 (PA2/PA3, 115200) <-> Cloud Virtual Terminal（打印 MQTT 上报，输入 '1'/'0' 下发风扇控制）
     * - PB0 (BTN_FAN_ON) / PB1 (BTN_FAN_OFF) -> 触发云端 MQTT +ECMTRECV 控制下发
     * - PC13 LED -> 收到网关经 LoRa 转发的 fan 控制指令后同步亮灭
     */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_6; gpio.GPIO_Mode = GPIO_Mode_IPD; GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_7; gpio.GPIO_Mode = GPIO_Mode_Out_PP; gpio.GPIO_Speed = GPIO_Speed_2MHz; GPIO_Init(GPIOA, &gpio);
    GPIO_ResetBits(GPIOA, GPIO_Pin_7); /* AUX = 0 */

    uart_init_common(USART1, 115200);
    uart_init_common(USART2, 115200);
    uart_init_common(USART3, 115200);

    static linebuf_t lb_lora, lb_nb;
    memset(&lb_lora, 0, sizeof(lb_lora));
    memset(&lb_nb, 0, sizeof(lb_nb));
    uint32_t last_sim_pkt_ms = 0;
    uint16_t pkt_seq = 0;

    uart_send_str(USART2, "=== Gateway NB-IoT & LoRa Cloud Sim ===\r\n");
    uart_send_str(USART2, "Type '1' = Cloud Fan ON, '0' = Cloud Fan OFF\r\n");

    while (1)
    {
        uint8_t ch;
        /* 1. 处理网关 LoRa 口 */
        while (rb_pop(&g_rb1, &ch))
        {
            if (linebuf_feed(&lb_lora, ch))
            {
                if (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_6))
                {
                    if (strncmp(lb_lora.line, "AT", 2) == 0)
                        uart_send_str(USART1, "OK\r\n");
                }
                else
                {
                    uart_send_str(USART2, "[LoRa Downlink] ");
                    uart_send_str(USART2, lb_lora.line);
                    uart_send_str(USART2, "\r\n");
                    if (strstr(lb_lora.line, "\"state\":1") != NULL)
                        GPIO_ResetBits(GPIOC, GPIO_Pin_13); /* 亮 */
                    else if (strstr(lb_lora.line, "\"state\":0") != NULL)
                        GPIO_SetBits(GPIOC, GPIO_Pin_13);   /* 灭 */
                }
            }
        }

        /* 2. 处理网关 NB-IoT AT 口 */
        while (rb_pop(&g_rb3, &ch))
        {
            if (linebuf_feed(&lb_nb, ch))
            {
                handle_nbiot_at(lb_nb.line, USART3, USART2);
            }
        }

        /* 3. MQTT 就绪后，每 6 秒模拟节点通过 LoRa 上报一帧传感器 JSON */
        if (g_nb_mqtt_ready && (g_ms - last_sim_pkt_ms >= 6000U))
        {
            last_sim_pkt_ms = g_ms;
            pkt_seq++;
            char pkt[160];
            float t = 24.5f + (float)(pkt_seq % 5U) * 0.6f;
            float h = 58.0f + (float)(pkt_seq % 4U) * 2.5f;
            float s = 44.0f + (float)(pkt_seq % 3U) * 3.0f;
            float l = 480.0f + (float)(pkt_seq % 5U) * 60.0f;
            float ph = 6.7f + (float)(pkt_seq % 3U) * 0.2f;
            uint16_t co2 = (uint16_t)(420U + (pkt_seq % 4U) * 120U);
            snprintf(pkt, sizeof(pkt),
                     "{\"temp\":%.1f,\"air_humi\":%.1f,\"soil_humi\":%.1f,"
                     "\"light\":%.1f,\"ph\":%.1f,\"co2\":%hu,\"time\":0}\r\n",
                     t, h, s, l, ph, co2);
            uart_send_str(USART1, pkt);
            uart_send_str(USART2, "[Sim Node -> LoRa] ");
            uart_send_str(USART2, pkt);
        }

        /* 4. 云端控制指令注入 (+ECMTRECV) */
        uint8_t send_fan = 0;
        while (rb_pop(&g_rb2, &ch))
        {
            if (ch == '1') send_fan = 1;
            else if (ch == '0') send_fan = 2;
        }
        if (btn_poll(0, GPIOB, GPIO_Pin_0)) send_fan = 1;
        if (btn_poll(1, GPIOB, GPIO_Pin_1)) send_fan = 2;

        if (g_nb_mqtt_ready && send_fan == 1)
        {
            uart_send_str(USART3, "+ECMTRECV: 0,1,\"farm/control/set\",{\"device\":\"fan\",\"state\":1}\r\n");
            uart_send_str(USART2, "[Cloud -> NB-IoT] Fan ON\r\n");
        }
        else if (g_nb_mqtt_ready && send_fan == 2)
        {
            uart_send_str(USART3, "+ECMTRECV: 0,2,\"farm/control/set\",{\"device\":\"fan\",\"state\":0}\r\n");
            uart_send_str(USART2, "[Cloud -> NB-IoT] Fan OFF\r\n");
        }

        __WFI();
    }

#else /* EMU_MODE_FULL_BRIDGE */
    /*
     * 双机联调全链路仿真模式：
     * - USART1 (PA9/PA10, 115200) <-> 采集节点 LoRa UART (PA6<-MD0_S, PA7->AUX_S=0)
     * - USART2 (PA2/PA3,  115200) <-> 网关节点 LoRa UART (PB12<-MD0_R, PB13->AUX_R=0)
     * - USART3 (PB10/PB11,115200) <-> 网关节点 NB-IoT UART
     * - PB0 (BTN_FAN_ON) / PB1 (BTN_FAN_OFF) -> 触发云端 MQTT +ECMTRECV 控制下发
     */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_6; gpio.GPIO_Mode = GPIO_Mode_IPD; GPIO_Init(GPIOA, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_7; gpio.GPIO_Mode = GPIO_Mode_Out_PP; gpio.GPIO_Speed = GPIO_Speed_2MHz; GPIO_Init(GPIOA, &gpio);
    GPIO_ResetBits(GPIOA, GPIO_Pin_7);  /* AUX_S = 0 */

    gpio.GPIO_Pin = GPIO_Pin_12; gpio.GPIO_Mode = GPIO_Mode_IPD; GPIO_Init(GPIOB, &gpio);
    gpio.GPIO_Pin = GPIO_Pin_13; gpio.GPIO_Mode = GPIO_Mode_Out_PP; gpio.GPIO_Speed = GPIO_Speed_2MHz; GPIO_Init(GPIOB, &gpio);
    GPIO_ResetBits(GPIOB, GPIO_Pin_13); /* AUX_R = 0 */

    uart_init_common(USART1, 115200);
    uart_init_common(USART2, 115200);
    uart_init_common(USART3, 115200);

    static linebuf_t lb_s, lb_r, lb_nb;
    memset(&lb_s, 0, sizeof(lb_s));
    memset(&lb_r, 0, sizeof(lb_r));
    memset(&lb_nb, 0, sizeof(lb_nb));

    while (1)
    {
        uint8_t ch;
        /* 1. 采集节点 LoRa 口 -> AT 应答 或 透明转发至网关 */
        while (rb_pop(&g_rb1, &ch))
        {
            if (linebuf_feed(&lb_s, ch))
            {
                if (strncmp(lb_s.line, "AT", 2) == 0)
                {
                    uart_send_str(USART1, "OK\r\n");
                }
                else
                {
                    uart_send_str(USART2, lb_s.line);
                    uart_send_str(USART2, "\r\n");
                }
            }
        }

        /* 2. 网关节点 LoRa 口 -> AT 应答 或 透明转发至采集节点 */
        while (rb_pop(&g_rb2, &ch))
        {
            if (linebuf_feed(&lb_r, ch))
            {
                if (strncmp(lb_r.line, "AT", 2) == 0)
                {
                    uart_send_str(USART2, "OK\r\n");
                }
                else
                {
                    uart_send_str(USART1, lb_r.line);
                    uart_send_str(USART1, "\r\n");
                }
            }
        }

        /* 3. 网关节点 NB-IoT 口 -> 完整 GA7 ECMT AT 协议应答 */
        while (rb_pop(&g_rb3, &ch))
        {
            if (linebuf_feed(&lb_nb, ch))
            {
                handle_nbiot_at(lb_nb.line, USART3, NULL);
            }
        }

        /* 4. 云端控制按钮 -> 注入 MQTT 下行控制 URC */
        if (g_nb_mqtt_ready && btn_poll(0, GPIOB, GPIO_Pin_0))
        {
            uart_send_str(USART3, "+ECMTRECV: 0,1,\"farm/control/set\",{\"device\":\"fan\",\"state\":1}\r\n");
            GPIO_ResetBits(GPIOC, GPIO_Pin_13);
        }
        if (g_nb_mqtt_ready && btn_poll(1, GPIOB, GPIO_Pin_1))
        {
            uart_send_str(USART3, "+ECMTRECV: 0,2,\"farm/control/set\",{\"device\":\"fan\",\"state\":0}\r\n");
            GPIO_SetBits(GPIOC, GPIO_Pin_13);
        }

        __WFI();
    }
#endif
}
