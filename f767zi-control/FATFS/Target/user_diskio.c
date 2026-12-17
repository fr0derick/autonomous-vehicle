/* USER CODE BEGIN Header */
/**
 ******************************************************************************
  * @file    user_diskio.c
  * @brief   This file includes a diskio driver skeleton to be completed by the user.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
 /* USER CODE END Header */

#ifdef USE_OBSOLETE_USER_CODE_SECTION_0
/*
 * Warning: the user section 0 is no more in use (starting from CubeMx version 4.16.0)
 * To be suppressed in the future.
 * Kept to ensure backward compatibility with previous CubeMx versions when
 * migrating projects.
 * User code previously added there should be copied in the new user sections before
 * the section contents can be deleted.
 */
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */
#endif

/* USER CODE BEGIN DECL */

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include "ff_gen_drv.h"
#include "user_diskio.h"
#include "sd_spi.h"

static volatile DSTATUS Stat = STA_NOINIT;

DSTATUS USER_initialize(BYTE pdrv);
DSTATUS USER_status(BYTE pdrv);
DRESULT USER_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count);

#if _USE_WRITE == 1
DRESULT USER_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count);
#endif

#if _USE_IOCTL == 1
DRESULT USER_ioctl(BYTE pdrv, BYTE cmd, void *buff);
#endif

Diskio_drvTypeDef USER_Driver =
{
    USER_initialize,
    USER_status,
    USER_read,
#if _USE_WRITE
    USER_write,
#endif
#if _USE_IOCTL
    USER_ioctl,
#endif
};

DSTATUS USER_initialize(BYTE pdrv)
{
    if (pdrv != 0)
        return STA_NOINIT;

    if (!SD_SPI_IsReady())
    {
        (void)SD_SPI_Init();
    }

    if (SD_SPI_IsReady())
        Stat = 0;
    else
        Stat = STA_NOINIT;

    return Stat;
}

DSTATUS USER_status(BYTE pdrv)
{
    if (pdrv != 0)
        return STA_NOINIT;

    if (SD_SPI_IsReady())
        Stat = 0;
    else
        Stat = STA_NOINIT;

    return Stat;
}

DRESULT USER_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count)
{
    if (pdrv != 0 || buff == NULL || count == 0)
        return RES_PARERR;

    if (USER_status(pdrv) & STA_NOINIT)
        return RES_NOTRDY;

    if (sector >= SD_SPI_GetSectorCount() ||
        count > SD_SPI_GetSectorCount() - sector)
        return RES_PARERR;

    if (SD_SPI_ReadBlocks(buff, sector, count) == HAL_OK)
        return RES_OK;

    return RES_ERROR;
}

#if _USE_WRITE == 1
DRESULT USER_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count)
{
    if (pdrv != 0 || buff == NULL || count == 0)
        return RES_PARERR;

    if (USER_status(pdrv) & STA_NOINIT)
        return RES_NOTRDY;

    if (sector >= SD_SPI_GetSectorCount() ||
        count > SD_SPI_GetSectorCount() - sector)
        return RES_PARERR;

    if (SD_SPI_WriteBlocks(buff, sector, count) == HAL_OK)
        return RES_OK;

    return RES_ERROR;
}
#endif

#if _USE_IOCTL == 1
DRESULT USER_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != 0)
        return RES_PARERR;

    if (USER_status(pdrv) & STA_NOINIT)
        return RES_NOTRDY;

    if (buff == NULL && cmd != CTRL_SYNC)
        return RES_PARERR;

    switch (cmd)
    {
        case CTRL_SYNC:
            return RES_OK;

        case GET_SECTOR_COUNT:
            *(DWORD *)buff = SD_SPI_GetSectorCount();
            return RES_OK;

        case GET_SECTOR_SIZE:
            *(WORD *)buff = 512;
            return RES_OK;

        case GET_BLOCK_SIZE:
            *(DWORD *)buff = 1;
            return RES_OK;

        default:
            return RES_PARERR;
    }
}

#endif /* _USE_IOCTL == 1 */

