#include "datalog.h"
#include "sd_spi.h"
#include "fatfs.h"
#include "ff_gen_drv.h"
#include "user_diskio.h"
#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart3;
extern UART_HandleTypeDef huart6;
extern Disk_drvTypeDef disk;

#define DATALOG_FILENAME        "LOG.CSV"
#define DATALOG_PERIOD_MS       1000U
#define DATALOG_HEARTBEAT_MS    1500U
#define DATALOG_REMOUNT_MS      3000U
#define DATALOG_SYNC_ROWS       5U

static uint8_t  sd_mounted      = 0U;
static uint8_t  file_open       = 0U;
static uint32_t rows_logged     = 0U;
static uint8_t  unsynced_rows   = 0U;
static uint32_t last_log_ms     = 0U;
static uint32_t last_status_ms  = 0U;
static uint32_t last_remount_ms = 0U;
static char     prev_mode[12]   = "";

static void debug_print(const char *msg)
{
    HAL_UART_Transmit(&huart3, (const uint8_t *)msg, (uint16_t)strlen(msg), 100U);
}

static void datalog_send_iot_status(void)
{
    char tx[24];
    int n = snprintf(tx, sizeof(tx), "SD:%u,%lu\n",
                     (unsigned int)sd_mounted, (unsigned long)rows_logged);
    if (n > 0)
    {
        HAL_UART_Transmit(&huart6, (uint8_t *)tx, (uint16_t)n, 20U);
    }
}

static uint8_t datalog_try_mount(void)
{
    char msg[64];

    (void)f_mount(NULL, USERPath, 0);
    disk.is_initialized[0] = 0U;

    if (SD_SPI_Init() != HAL_OK)
    {
        sd_mounted = 0U;
        debug_print("[SD] SD CARD INIT FAILED!\r\n");
        return 0U;
    }

    debug_print("[SD] SD Card initialized!\r\n");

    if (retUSER != 0U)
    {
        sd_mounted = 0U;
        debug_print("[SD] FATFS DRIVER LINK FAILED!\r\n");
        return 0U;
    }

    FRESULT fres = f_mount(&USERFatFS, USERPath, 1);
    if (fres == FR_OK)
    {
        sd_mounted = 1U;
        debug_print("[SD] FatFs mount successful! (Privacy Gate: READY)\r\n");
        return 1U;
    }

    sd_mounted = 0U;
    snprintf(msg, sizeof(msg), "[SD] FATFS MOUNT ERROR: %d\r\n", (int)fres);
    debug_print(msg);
    return 0U;
}

void datalog_on(void)
{
    sd_mounted    = 0U;
    file_open     = 0U;
    rows_logged   = 0U;
    unsynced_rows = 0U;
    prev_mode[0]  = '\0';

    HAL_Delay(50);

    uint32_t now    = HAL_GetTick();
    last_log_ms     = now;
    last_status_ms  = now;
    last_remount_ms = now;

    (void)datalog_try_mount();
    datalog_send_iot_status();
}

void datalog_use(int unlocked, const char *mode_str, const char *maze_state,
                 int front_cm, long avg_rpm, const char *colour_str,
                 uint8_t force_sync)
{
    uint32_t now = HAL_GetTick();

    /* 1. Enforce STATE_LOCKED privacy gate: seal file and block all writes */
    if (!unlocked)
    {
        if (file_open)
        {
            (void)f_sync(&USERFile);
            (void)f_close(&USERFile);
            file_open     = 0U;
            unsynced_rows = 0U;
            prev_mode[0]  = '\0';
            debug_print("[SD] Vehicle LOCKED -> flushed & closed LOG.CSV\r\n");
        }

        if ((now - last_status_ms) >= DATALOG_HEARTBEAT_MS)
        {
            last_status_ms = now;
            datalog_send_iot_status();
        }
        return;
    }

    /* 2. Hot-plug retry every 3 s if SD card was inserted after boot */
    if (!sd_mounted && ((now - last_remount_ms) >= DATALOG_REMOUNT_MS))
    {
        last_remount_ms = now;
        if (datalog_try_mount())
        {
            datalog_send_iot_status();
        }
    }

    /* 3. Log at 1 Hz or immediately on driving-mode change while UNLOCKED */
    const char *m_safe  = (mode_str != NULL && mode_str[0] != '\0') ? mode_str : "STOP";
    const char *st_safe = (maze_state != NULL && maze_state[0] != '\0') ? maze_state : "IDLE";
    const char *c_safe  = (colour_str != NULL && colour_str[0] != '\0') ? colour_str : "---";
    uint8_t mode_changed = (strcmp(m_safe, prev_mode) != 0) ? 1U : 0U;

    if (sd_mounted && (mode_changed || ((now - last_log_ms) >= DATALOG_PERIOD_MS)))
    {
        last_log_ms = now;
        strncpy(prev_mode, m_safe, sizeof(prev_mode) - 1U);
        prev_mode[sizeof(prev_mode) - 1U] = '\0';

        UINT bw = 0U;
        if (!file_open)
        {
            if (f_open(&USERFile, DATALOG_FILENAME, FA_OPEN_APPEND | FA_WRITE) == FR_OK)
            {
                file_open = 1U;
                if (f_size(&USERFile) == 0U)
                {
                    const char *hdr = "time_ms,mode,maze_state,front_cm,rpm,colour\r\n";
                    (void)f_write(&USERFile, hdr, (UINT)strlen(hdr), &bw);
                }
            }
            else
            {
                sd_mounted      = 0U;
                last_remount_ms = now;
                datalog_send_iot_status();
            }
        }

        if (file_open)
        {
            char csv_line[80];
            int len = snprintf(csv_line, sizeof(csv_line), "%lu,%s,%s,%d,%ld,%s\r\n",
                               (unsigned long)now, m_safe, st_safe, front_cm, avg_rpm, c_safe);
            if (len > 0)
            {
                FRESULT wres = f_write(&USERFile, csv_line, (UINT)len, &bw);
                if (wres == FR_OK && bw == (UINT)len)
                {
                    rows_logged++;
                    unsynced_rows++;

                    if (force_sync || mode_changed || (unsynced_rows >= DATALOG_SYNC_ROWS))
                    {
                        if (f_sync(&USERFile) != FR_OK)
                        {
                            (void)f_close(&USERFile);
                            file_open       = 0U;
                            sd_mounted      = 0U;
                            last_remount_ms = now;
                            debug_print("[SD] Sync error -> card unmounted\r\n");
                        }
                        else
                        {
                            unsynced_rows = 0U;
                        }
                    }

                    last_status_ms = now;
                    datalog_send_iot_status();
                }
                else
                {
                    (void)f_close(&USERFile);
                    file_open       = 0U;
                    sd_mounted      = 0U;
                    last_remount_ms = now;
                    debug_print("[SD] Write error -> card unmounted\r\n");
                    datalog_send_iot_status();
                }
            }
        }
    }
    else if (file_open && force_sync && (unsynced_rows > 0U))
    {
        if (f_sync(&USERFile) == FR_OK)
        {
            unsynced_rows = 0U;
        }
    }

    if ((now - last_status_ms) >= DATALOG_HEARTBEAT_MS)
    {
        last_status_ms = now;
        datalog_send_iot_status();
    }
}

void datalog_off(void)
{
    if (file_open)
    {
        (void)f_sync(&USERFile);
        (void)f_close(&USERFile);
        file_open = 0U;
    }
    if (sd_mounted)
    {
        (void)f_mount(NULL, USERPath, 0);
        sd_mounted = 0U;
    }
}

uint8_t datalog_is_mounted(void)
{
    return sd_mounted;
}

uint32_t datalog_get_rows(void)
{
    return rows_logged;
}
