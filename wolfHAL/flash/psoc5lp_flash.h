/* psoc5lp_flash.h
 *
 * Copyright (C) 2026 wolfSSL Inc.
 *
 * This file is part of wolfHAL.
 *
 * wolfHAL is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfHAL is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1335, USA
 */

#ifndef WHAL_PSOC5LP_FLASH_H
#define WHAL_PSOC5LP_FLASH_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/flash/flash.h>
#include <wolfHAL/timeout.h>

/*
 * @file psoc5lp_flash.h
 * @brief PSoC 5LP program flash through the system performance controller
 * (SPC).
 *
 * The flash is arrays of 64 KB, each 256 rows of 256 bytes. With ECC
 * disabled every row also carries 32 configuration bytes, readable at
 * 0x48000000 + array * 0x2000 + row * 32; a row write must load them too,
 * so Write reads them back and keeps them. Write takes any address and
 * length: each row it touches is read, merged and rewritten (Write Row
 * erases the row first). Erase clears every 16 KB sector (64 rows) the
 * range touches. The CPU stalls on flash fetches while the SPC is busy, so
 * code may run from flash. The board powers the SPC
 * (whal_Psoc5lp_Clock_EnableSpc()) before Init.
 */

#define WHAL_PSOC5LP_FLASH_ROW_SZ    256
#define WHAL_PSOC5LP_FLASH_SECTOR_SZ 0x4000

typedef struct whal_Psoc5lp_Flash_Cfg {
    size_t startAddr;        /* Address of flash offset 0, must be 0 */
    size_t size;             /* Flash size in bytes */
    uintptr_t cfgBase;       /* Row configuration bytes */
    whal_Timeout *timeout;   /* Bounds each SPC command */
} whal_Psoc5lp_Flash_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_PSOC5LP_FLASH_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Flash whal_Psoc5lp_Flash_Dev;

#ifndef WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING
/*
 * @brief Driver instance for PSoC 5LP flash.
 */
extern const whal_FlashDriver whal_Psoc5lp_Flash_Driver;

/*
 * @brief Check the configuration.
 *
 * @param flashDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Ready.
 * @retval WHAL_EINVAL  Bad configuration.
 */
whal_Error whal_Psoc5lp_Flash_Init(whal_Flash *flashDev);
/*
 * @brief No-op.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Psoc5lp_Flash_Deinit(whal_Flash *flashDev);
/*
 * @brief No-op: row protection is not managed by this driver.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Psoc5lp_Flash_Lock(whal_Flash *flashDev, size_t addr,
                                   size_t len);
/*
 * @brief No-op: row protection is not managed by this driver.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Psoc5lp_Flash_Unlock(whal_Flash *flashDev, size_t addr,
                                     size_t len);
/*
 * @brief Copy bytes out of flash.
 *
 * @retval WHAL_SUCCESS Data read.
 * @retval WHAL_EINVAL  Null buffer or range outside the flash.
 */
whal_Error whal_Psoc5lp_Flash_Read(whal_Flash *flashDev, size_t addr,
                                   void *data, size_t dataSz);
/*
 * @brief Rewrite every row in [addr, addr + dataSz), keeping the bytes
 * outside the request. The source may be in flash.
 *
 * @retval WHAL_SUCCESS   Rows written.
 * @retval WHAL_EINVAL    Null data or range outside the flash.
 * @retval WHAL_EHARDWARE The SPC refused a command or reported an error.
 * @retval WHAL_ETIMEOUT  The SPC stayed busy.
 */
whal_Error whal_Psoc5lp_Flash_Write(whal_Flash *flashDev, size_t addr,
                                    const void *data, size_t dataSz);
/*
 * @brief Erase every sector that overlaps [addr, addr + dataSz).
 *
 * @retval WHAL_SUCCESS   Sectors erased.
 * @retval WHAL_EINVAL    Range outside the flash.
 * @retval WHAL_EHARDWARE The SPC refused a command or reported an error.
 * @retval WHAL_ETIMEOUT  The SPC stayed busy.
 */
whal_Error whal_Psoc5lp_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                    size_t dataSz);
#endif /* !WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING */

#endif /* WHAL_PSOC5LP_FLASH_H */
