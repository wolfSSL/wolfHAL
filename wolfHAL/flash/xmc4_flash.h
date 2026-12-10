/* xmc4_flash.h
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

#ifndef WHAL_XMC4_FLASH_H
#define WHAL_XMC4_FLASH_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/flash/flash.h>

/*
 * @file xmc4_flash.h
 * @brief Infineon XMC4000 embedded program flash (PFLASH) driver.
 *
 * Addresses are in the uncached alias (startAddr must be 0x0C000000;
 * the same cells read cached at 0x08000000). The flash is one bank, so it
 * cannot be read while it is busy: erase and program run in one routine,
 * with interrupts masked, that the board places in RAM by defining
 * WHAL_CFG_XMC4_FLASH_RAMFUNC in wolfHAL_board.h (XMC4700 RM 8.4).
 *
 * The erased state is all zero. The cells carry ECC, so a 256-byte page
 * may be programmed only once per erase. Write takes any address and
 * length and programs every page it touches whole, with 0x00 (the erased
 * value) outside the request: a page already written must be erased
 * before any other part of it is written. Erase takes whole physical
 * sectors: 16 KB for the first 128 KB, then one 128 KB sector, then 256 KB
 * sectors.
 */

#define WHAL_XMC4_FLASH_PAGE_SZ 256

typedef struct whal_Xmc4_Flash_Cfg {
    size_t startAddr;        /* Uncached address of flash offset 0 */
    size_t size;             /* Flash size in bytes */
} whal_Xmc4_Flash_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_XMC4_FLASH_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Flash whal_Xmc4_Flash_Dev;

#ifndef WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING
/*
 * @brief Driver instance for XMC4 flash.
 */
extern const whal_FlashDriver whal_Xmc4_Flash_Driver;

/*
 * @brief Check the configuration and that the RAM routine is in RAM.
 *
 * @param flashDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS   Ready.
 * @retval WHAL_EINVAL    Bad configuration, or startAddr is not 0x0C000000.
 * @retval WHAL_EHARDWARE The erase/program routine is not in RAM.
 */
whal_Error whal_Xmc4_Flash_Init(whal_Flash *flashDev);
/*
 * @brief No-op.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Flash_Deinit(whal_Flash *flashDev);
/*
 * @brief No-op: sector protection (UCB) is not managed by this driver.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Flash_Lock(whal_Flash *flashDev, size_t addr,
                                size_t len);
/*
 * @brief No-op: sector protection (UCB) is not managed by this driver.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Flash_Unlock(whal_Flash *flashDev, size_t addr,
                                  size_t len);
/*
 * @brief Copy bytes out of flash.
 *
 * @retval WHAL_SUCCESS Data read.
 * @retval WHAL_EINVAL  Null buffer or range outside the flash.
 */
whal_Error whal_Xmc4_Flash_Read(whal_Flash *flashDev, size_t addr,
                                void *data, size_t dataSz);
/*
 * @brief Program every page in [addr, addr + dataSz). The source may be in
 * flash.
 *
 * @retval WHAL_SUCCESS   All pages programmed and verified by the
 *                        controller.
 * @retval WHAL_EINVAL    Null data or range outside the flash.
 * @retval WHAL_EHARDWARE The controller reported an error.
 * @retval WHAL_ETIMEOUT  The controller stayed busy and reset to read
 *                        recovered it. If it stays busy, the driver
 *                        resets the part rather than return into flash.
 */
whal_Error whal_Xmc4_Flash_Write(whal_Flash *flashDev, size_t addr,
                                 const void *data, size_t dataSz);
/*
 * @brief Erase every sector in [addr, addr + dataSz).
 *
 * @retval WHAL_SUCCESS   Sectors erased.
 * @retval WHAL_EINVAL    Range outside the flash or not on sector
 *                        boundaries.
 * @retval WHAL_EHARDWARE The controller reported an error.
 * @retval WHAL_ETIMEOUT  The controller stayed busy and reset to read
 *                        recovered it. If it stays busy, the driver
 *                        resets the part rather than return into flash.
 */
whal_Error whal_Xmc4_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                 size_t dataSz);
#endif /* !WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING */

/*
 * @brief Set the program flash wait states (FCON.WSPFLASH), as access
 * cycles. Raise it before raising fCPU (XMC4700 RM 8.7.2).
 *
 * @retval WHAL_SUCCESS Set.
 * @retval WHAL_EINVAL  Out of range.
 */
whal_Error whal_Xmc4_Flash_Ext_SetWaitStates(uint32_t waitStates);

#endif /* WHAL_XMC4_FLASH_H */
