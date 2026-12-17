#ifndef SD_SPI_H
#define SD_SPI_H

#include "main.h"
#include <stdint.h>

HAL_StatusTypeDef SD_SPI_Init(void);
uint8_t SD_SPI_IsReady(void);
uint32_t SD_SPI_GetSectorCount(void);
HAL_StatusTypeDef SD_SPI_ReadBlocks(uint8_t *buffer, uint32_t sector, uint32_t count);
HAL_StatusTypeDef SD_SPI_WriteBlocks(const uint8_t *buffer, uint32_t sector, uint32_t count);

#endif /* SD_SPI_H */
