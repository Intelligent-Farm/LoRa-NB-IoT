/**
 * @file    w25q64_spi.c
 * @brief   W25Q64 外部 Flash 硬件 SPI1 底层初始化、片选控制与字节收发实现
 */
#include "w25q64_spi.h"
#include "delay.h"

void w25q64_spi_init(void)
{
    GPIO_InitTypeDef gpio;
    SPI_InitTypeDef spi;

    W25Q64_GPIO_CLK_ENABLE();
    W25Q64_SPI_CLK_ENABLE();

    /* 1. 先配置软件片选 /CS (PA4) 为推挽输出并置高，确保上电阶段片选保持高电平 */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = W25Q64_CS_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(W25Q64_CS_GPIO_PORT, &gpio);
    GPIO_SetBits(W25Q64_CS_GPIO_PORT, W25Q64_CS_GPIO_PIN);

    /* 2. SCK (PA5) 与 MOSI (PA7)：复用推挽输出 */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = W25Q64_SCK_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(W25Q64_SCK_GPIO_PORT, &gpio);

    gpio.GPIO_Pin = W25Q64_MOSI_GPIO_PIN;
    GPIO_Init(W25Q64_MOSI_GPIO_PORT, &gpio);

    /* 3. MISO (PA6)：上拉输入（未接 Flash 时稳定读出 0xFF，便于硬件诊断） */
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = W25Q64_MISO_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(W25Q64_MISO_GPIO_PORT, &gpio);

    /* 4. 配置 SPI1 主机：Mode 0 (CPOL=0, CPHA=0)、8 位 MSB、软件 NSS */
    SPI_I2S_DeInit(W25Q64_SPI_INTERFACE);
    SPI_StructInit(&spi);
    spi.SPI_Direction = SPI_Direction_2Lines_FullDuplex;
    spi.SPI_Mode = SPI_Mode_Master;
    spi.SPI_DataSize = SPI_DataSize_8b;
    spi.SPI_CPOL = SPI_CPOL_Low;
    spi.SPI_CPHA = SPI_CPHA_1Edge;
    spi.SPI_NSS = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = W25Q64_SPI_PRESCALER;
    spi.SPI_FirstBit = SPI_FirstBit_MSB;
    spi.SPI_CRCPolynomial = 7U;
    SPI_Init(W25Q64_SPI_INTERFACE, &spi);
    SPI_Cmd(W25Q64_SPI_INTERFACE, ENABLE);
}

void w25q64_spi_start(void)
{
    GPIO_ResetBits(W25Q64_CS_GPIO_PORT, W25Q64_CS_GPIO_PIN);
    delay_us(1);
}

void w25q64_spi_stop(void)
{
    (void)spi_wait_not_busy(W25Q64_SPI_INTERFACE);
    GPIO_SetBits(W25Q64_CS_GPIO_PORT, W25Q64_CS_GPIO_PIN);
    delay_us(1);
}

uint8_t w25q64_spi_transfer_byte(uint8_t tx_byte, uint8_t *rx_byte)
{
    return spi_transfer_byte(W25Q64_SPI_INTERFACE, tx_byte, rx_byte);
}

uint8_t w25q64_spi_transfer_buf(const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len)
{
    return spi_transfer_buf(W25Q64_SPI_INTERFACE, tx_buf, rx_buf, len);
}
