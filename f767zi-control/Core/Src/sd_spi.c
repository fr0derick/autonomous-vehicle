#include "sd_spi.h"
#include <string.h>
#include <stdint.h>
#include <stddef.h>

extern SPI_HandleTypeDef hspi3;

/* Chip Select - PE3 */
#define SD_CS_LOW()          HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET)
#define SD_CS_HIGH()         HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET)

#define CMD0                 0U
#define CMD8                 8U
#define CMD9                 9U
#define CMD16                16U
#define CMD17                17U
#define CMD24                24U
#define CMD55                55U
#define CMD58                58U
#define ACMD41               41U

#define TOKEN_START_BLOCK    0xFEU
#define TOKEN_DATA_ACCEPTED  0x05U
#define SD_BLOCK_SIZE        512U

#define SD_TYPE_SDSC         0x01U
#define SD_TYPE_SDHC         0x02U

static uint8_t  card_type        = 0U;
static uint8_t  card_initialized = 0U;
static uint32_t sector_count     = 0U;

volatile uint8_t sd_spi_error = 0U;

static void SD_SPI_SetPrescaler(uint32_t prescaler)
{
    __HAL_SPI_DISABLE(&hspi3);
    MODIFY_REG(hspi3.Instance->CR1, SPI_CR1_BR, prescaler);
    hspi3.Init.BaudRatePrescaler = prescaler;
    __HAL_SPI_ENABLE(&hspi3);
}

static uint8_t SD_SPI_Transfer(uint8_t data)
{
    uint8_t rx = 0xFFU;
    if (HAL_SPI_TransmitReceive(&hspi3, &data, &rx, 1U, 100U) != HAL_OK)
    {
        sd_spi_error = 1U;
        return 0xFFU;
    }
    return rx;
}

static HAL_StatusTypeDef SD_SPI_TransmitBuffer(const uint8_t *buffer, uint16_t length)
{
    uint8_t rx_sink[16];
    while (length > 0U)
    {
        uint16_t chunk = (length > sizeof(rx_sink)) ? (uint16_t)sizeof(rx_sink) : length;
        if (HAL_SPI_TransmitReceive(&hspi3, (uint8_t *)buffer, rx_sink, chunk, 100U) != HAL_OK)
        {
            sd_spi_error = 1U;
            return HAL_ERROR;
        }
        buffer += chunk;
        length -= chunk;
    }
    return HAL_OK;
}

static HAL_StatusTypeDef SD_SPI_ReceiveBuffer(uint8_t *buffer, uint16_t length)
{
    uint8_t tx_ff[16];
    memset(tx_ff, 0xFF, sizeof(tx_ff));
    while (length > 0U)
    {
        uint16_t chunk = (length > sizeof(tx_ff)) ? (uint16_t)sizeof(tx_ff) : length;
        if (HAL_SPI_TransmitReceive(&hspi3, tx_ff, buffer, chunk, 100U) != HAL_OK)
        {
            sd_spi_error = 1U;
            return HAL_ERROR;
        }
        buffer += chunk;
        length -= chunk;
    }
    return HAL_OK;
}

static uint8_t SD_WaitReady(uint32_t timeout)
{
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout)
    {
        if (SD_SPI_Transfer(0xFFU) == 0xFFU)
        {
            return 1U;
        }
        if (sd_spi_error)
        {
            return 0U;
        }
    }
    return 0U;
}

static uint8_t SD_SendCommand(uint8_t cmd, uint32_t arg)
{
    uint8_t response = 0xFFU;
    uint8_t crc = 0x01U;

    SD_CS_HIGH();
    SD_SPI_Transfer(0xFFU);
    SD_CS_LOW();

    if (cmd == CMD0)
    {
        SD_SPI_Transfer(0xFFU);
    }
    else if (!SD_WaitReady(500U))
    {
        SD_CS_HIGH();
        return 0xFFU;
    }

    SD_SPI_Transfer((uint8_t)(0x40U | cmd));
    SD_SPI_Transfer((uint8_t)(arg >> 24));
    SD_SPI_Transfer((uint8_t)(arg >> 16));
    SD_SPI_Transfer((uint8_t)(arg >> 8));
    SD_SPI_Transfer((uint8_t)arg);

    if (cmd == CMD0)
    {
        crc = 0x95U;
    }
    else if (cmd == CMD8)
    {
        crc = 0x87U;
    }
    SD_SPI_Transfer(crc);

    for (uint8_t i = 0U; i < 12U; i++)
    {
        response = SD_SPI_Transfer(0xFFU);
        if (sd_spi_error)
        {
            SD_CS_HIGH();
            return 0xFFU;
        }
        if ((response & 0x80U) == 0U)
        {
            return response;
        }
    }

    return 0xFFU;
}

static HAL_StatusTypeDef SD_ReadData(uint8_t *buffer, uint16_t length)
{
    uint8_t token = 0xFFU;
    uint32_t start = HAL_GetTick();

    if (buffer == NULL || length == 0U)
    {
        return HAL_ERROR;
    }

    while ((HAL_GetTick() - start) < 1000U)
    {
        token = SD_SPI_Transfer(0xFFU);
        if (sd_spi_error)
        {
            return HAL_ERROR;
        }
        if (token == TOKEN_START_BLOCK)
        {
            break;
        }
    }

    if (token != TOKEN_START_BLOCK)
    {
        return HAL_ERROR;
    }

    if (SD_SPI_ReceiveBuffer(buffer, length) != HAL_OK)
    {
        return HAL_ERROR;
    }

    SD_SPI_Transfer(0xFFU);
    SD_SPI_Transfer(0xFFU);

    return sd_spi_error ? HAL_ERROR : HAL_OK;
}

HAL_StatusTypeDef SD_SPI_Init(void)
{
    uint8_t response = 0xFFU;
    uint8_t r7[4];
    uint8_t ocr[4];
    uint8_t csd[16];
    uint32_t start;

    card_initialized = 0U;
    card_type        = 0U;
    sector_count     = 0U;
    sd_spi_error     = 0U;

    /* 187.5 kHz (48 MHz APB1 / 256) during SD card startup handshake */
    SD_SPI_SetPrescaler(SPI_BAUDRATEPRESCALER_256);
    SD_CS_HIGH();

    for (uint8_t i = 0U; i < 12U; i++)
    {
        SD_SPI_Transfer(0xFFU);
    }
    if (sd_spi_error)
    {
        return HAL_ERROR;
    }

    /* CMD0: reset card into SPI mode (up to 5 tries for cold power-up) */
    for (uint8_t attempt = 0U; attempt < 5U; attempt++)
    {
        response = SD_SendCommand(CMD0, 0U);
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);
        if (response == 0x01U)
        {
            break;
        }
        HAL_Delay(10);
    }

    if (response != 0x01U)
    {
        return HAL_ERROR;
    }

    /* CMD8: check card version and voltage */
    response = SD_SendCommand(CMD8, 0x000001AAUL);
    if (response == 0x01U)
    {
        for (uint8_t i = 0U; i < 4U; i++)
        {
            r7[i] = SD_SPI_Transfer(0xFFU);
        }
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        if (sd_spi_error || r7[2] != 0x01U || r7[3] != 0xAAU)
        {
            return HAL_ERROR;
        }
        card_type = SD_TYPE_SDHC;
    }
    else if (response == 0x05U)
    {
        card_type = SD_TYPE_SDSC;
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);
    }
    else
    {
        SD_CS_HIGH();
        return HAL_ERROR;
    }

    /* ACMD41: initialise card */
    start = HAL_GetTick();
    do
    {
        response = SD_SendCommand(CMD55, 0U);
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        if (response != 0x01U && response != 0x00U)
        {
            return HAL_ERROR;
        }

        response = SD_SendCommand(
            ACMD41,
            (card_type == SD_TYPE_SDHC) ? 0x40000000UL : 0UL
        );
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        if (response == 0x00U)
        {
            break;
        }
        HAL_Delay(10);
    } while ((HAL_GetTick() - start) < 1500U);

    if (response != 0x00U)
    {
        return HAL_ERROR;
    }

    /* CMD58: read OCR register */
    response = SD_SendCommand(CMD58, 0U);
    if (response != 0x00U)
    {
        SD_CS_HIGH();
        return HAL_ERROR;
    }

    for (uint8_t i = 0U; i < 4U; i++)
    {
        ocr[i] = SD_SPI_Transfer(0xFFU);
    }
    SD_CS_HIGH();
    SD_SPI_Transfer(0xFFU);

    if (sd_spi_error)
    {
        return HAL_ERROR;
    }

    card_type = (ocr[0] & 0x40U) ? SD_TYPE_SDHC : SD_TYPE_SDSC;

    if (card_type == SD_TYPE_SDSC)
    {
        response = SD_SendCommand(CMD16, SD_BLOCK_SIZE);
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);
        if (response != 0x00U)
        {
            return HAL_ERROR;
        }
    }

    /* CMD9: read CSD register */
    response = SD_SendCommand(CMD9, 0U);
    if (response == 0x00U && SD_ReadData(csd, 16U) == HAL_OK)
    {
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        if ((csd[0] >> 6) == 1U)
        {
            uint32_t c_size =
                ((uint32_t)(csd[7] & 0x3FU) << 16) |
                ((uint32_t)csd[8] << 8) |
                (uint32_t)csd[9];
            sector_count = (c_size + 1U) * 1024U;
        }
        else
        {
            uint32_t read_bl_len = csd[5] & 0x0FU;
            uint32_t c_size =
                ((uint32_t)(csd[6] & 0x03U) << 10) |
                ((uint32_t)csd[7] << 2) |
                ((uint32_t)(csd[8] & 0xC0U) >> 6);
            uint32_t c_size_mult =
                ((uint32_t)(csd[9] & 0x03U) << 1) |
                ((uint32_t)(csd[10] & 0x80U) >> 7);
            uint64_t block_length   = 1ULL << read_bl_len;
            uint64_t block_count    = ((uint64_t)c_size + 1ULL) << (c_size_mult + 2U);
            uint64_t capacity_bytes = block_count * block_length;
            sector_count            = (uint32_t)(capacity_bytes / SD_BLOCK_SIZE);
        }
    }
    else
    {
        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);
    }

    if (sector_count == 0U)
    {
        sector_count = 0x00FFFFFFU;
    }

    if (sd_spi_error)
    {
        return HAL_ERROR;
    }

    /* Step SPI3 up to 3 MHz (48 MHz / 16) so 512-byte sector I/O takes ~1.4 ms */
    SD_SPI_SetPrescaler(SPI_BAUDRATEPRESCALER_16);
    card_initialized = 1U;
    return HAL_OK;
}

uint8_t SD_SPI_IsReady(void)
{
    return card_initialized;
}

uint32_t SD_SPI_GetSectorCount(void)
{
    return sector_count;
}

HAL_StatusTypeDef SD_SPI_ReadBlocks(uint8_t *buffer, uint32_t sector, uint32_t count)
{
    if (!card_initialized || buffer == NULL || count == 0U)
    {
        return HAL_ERROR;
    }

    while (count > 0U)
    {
        uint32_t address = (card_type == SD_TYPE_SDHC) ? sector : (sector * SD_BLOCK_SIZE);

        if (SD_SendCommand(CMD17, address) != 0x00U ||
            SD_ReadData(buffer, SD_BLOCK_SIZE) != HAL_OK)
        {
            SD_CS_HIGH();
            card_initialized = 0U;
            return HAL_ERROR;
        }

        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        buffer += SD_BLOCK_SIZE;
        sector++;
        count--;
    }

    return HAL_OK;
}

HAL_StatusTypeDef SD_SPI_WriteBlocks(const uint8_t *buffer, uint32_t sector, uint32_t count)
{
    if (!card_initialized || buffer == NULL || count == 0U)
    {
        return HAL_ERROR;
    }

    while (count > 0U)
    {
        uint32_t address = (card_type == SD_TYPE_SDHC) ? sector : (sector * SD_BLOCK_SIZE);

        if (SD_SendCommand(CMD24, address) != 0x00U)
        {
            SD_CS_HIGH();
            card_initialized = 0U;
            return HAL_ERROR;
        }

        SD_SPI_Transfer(0xFFU);
        SD_SPI_Transfer(TOKEN_START_BLOCK);

        if (SD_SPI_TransmitBuffer(buffer, SD_BLOCK_SIZE) != HAL_OK)
        {
            SD_CS_HIGH();
            card_initialized = 0U;
            return HAL_ERROR;
        }

        SD_SPI_Transfer(0xFFU);
        SD_SPI_Transfer(0xFFU);

        uint8_t response = SD_SPI_Transfer(0xFFU);
        if ((response & 0x1FU) != TOKEN_DATA_ACCEPTED || !SD_WaitReady(1000U))
        {
            SD_CS_HIGH();
            card_initialized = 0U;
            return HAL_ERROR;
        }

        SD_CS_HIGH();
        SD_SPI_Transfer(0xFFU);

        buffer += SD_BLOCK_SIZE;
        sector++;
        count--;
    }

    return HAL_OK;
}
