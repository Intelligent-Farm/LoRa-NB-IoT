/**
 * @file    spi.c
 * @brief   STM32F10x 硬件 SPI 主机通用收发 BSP 实现（带毫秒超时保护）
 */
#include "spi.h"
#include "app_config.h"
#include "delay.h"
#include <stddef.h>

/**
 * @brief  等待指定 SPI 外设的状态标志达到期望状态（带毫秒超时保护）
 * @param[in] SPIx     SPI 外设句柄（SPI1 / SPI2）
 * @param[in] flag     待等待的 SPI_I2S_FLAG_* 标志位
 * @param[in] expected 期望状态（SET 或 RESET）
 * @retval SPI_EOK      标志已达到期望状态
 * @retval SPI_ETIMEOUT 超时仍未满足
 */
static uint8_t spi_wait_flag_state(SPI_TypeDef *SPIx, uint16_t flag, FlagStatus expected)
{
    uint32_t start = get_ms();

    while (SPI_I2S_GetFlagStatus(SPIx, flag) != expected)
    {
        if ((uint32_t)(get_ms() - start) >= APP_SPI_TIMEOUT_MS)
        {
            return SPI_ETIMEOUT;
        }
    }
    return SPI_EOK;
}

uint8_t spi_wait_not_busy(SPI_TypeDef *SPIx)
{
    if (SPIx == NULL)
    {
        return SPI_EINVAL;
    }
    return spi_wait_flag_state(SPIx, SPI_I2S_FLAG_BSY, RESET);
}

uint8_t spi_transfer_byte(SPI_TypeDef *SPIx, uint8_t tx_byte, uint8_t *rx_byte)
{
    uint8_t received;

    if (SPIx == NULL)
    {
        return SPI_EINVAL;
    }

    if (spi_wait_flag_state(SPIx, SPI_I2S_FLAG_TXE, SET) != SPI_EOK)
    {
        return SPI_ETIMEOUT;
    }
    SPI_I2S_SendData(SPIx, tx_byte);

    if (spi_wait_flag_state(SPIx, SPI_I2S_FLAG_RXNE, SET) != SPI_EOK)
    {
        return SPI_ETIMEOUT;
    }
    received = (uint8_t)SPI_I2S_ReceiveData(SPIx);
    if (rx_byte != NULL)
    {
        *rx_byte = received;
    }
    return SPI_EOK;
}

uint8_t spi_transfer_buf(SPI_TypeDef *SPIx, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len)
{
    uint32_t i;

    if (SPIx == NULL)
    {
        return SPI_EINVAL;
    }

    for (i = 0U; i < len; i++)
    {
        uint8_t tx = (tx_buf != NULL) ? tx_buf[i] : 0xFFU;
        uint8_t rx = 0xFFU;
        if (spi_transfer_byte(SPIx, tx, &rx) != SPI_EOK)
        {
            return SPI_ETIMEOUT;
        }
        if (rx_buf != NULL)
        {
            rx_buf[i] = rx;
        }
    }
    return SPI_EOK;
}
