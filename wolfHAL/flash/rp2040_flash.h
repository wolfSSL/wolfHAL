/* rp2040_flash.h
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

#ifndef WHAL_RP2040_FLASH_H
#define WHAL_RP2040_FLASH_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/flash/flash.h>

/*
 * @file rp2040_flash.h
 * @brief RP2040 external QSPI flash driver, through the boot ROM.
 *
 * The RP2040 runs code from the flash it writes, by execute-in-place
 * (XIP). Erase and program leave XIP mode, so they run in one routine
 * placed in the .ramfunc section, which the linker script must put in
 * RAM. With interrupts off, that routine calls only boot ROM functions
 * (RP2040 datasheet 2.8.3.1.3) and then a RAM copy of the second-stage
 * boot (boot2, the first 256 bytes of flash) to restore XIP. When quad XIP
 * was selected with whal_Rp2040_Flash_Ext_SetQuadXip(), it is restored as
 * well.
 *
 * Addresses are XIP addresses (startAddr is normally 0x10000000). Write
 * takes any address and length: bytes of a 256-byte page outside the
 * request are programmed as 0xFF, which leaves NOR flash unchanged. The
 * source may itself be in flash; it is staged in RAM first.
 *
 * Interrupts are masked during each erase or program. The other core must
 * not run from flash at the same time.
 */

#define WHAL_RP2040_FLASH_PAGE_SZ   256
#define WHAL_RP2040_FLASH_SECTOR_SZ 4096

typedef struct whal_Rp2040_Flash_Cfg {
    size_t startAddr;        /* XIP address of flash offset 0 */
    size_t size;             /* Flash size in bytes */
} whal_Rp2040_Flash_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_RP2040_FLASH_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Flash whal_Rp2040_Flash_Dev;

#ifndef WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING
/*
 * @brief Driver instance for RP2040 flash.
 */
extern const whal_FlashDriver whal_Rp2040_Flash_Driver;

/*
 * @brief Look up the boot ROM flash functions and copy boot2 to RAM.
 *
 * @param flashDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS    Ready.
 * @retval WHAL_EINVAL     Bad configuration.
 * @retval WHAL_EHARDWARE  A boot ROM function is missing, or the linker
 *                         script left the .ramfunc section outside RAM.
 */
whal_Error whal_Rp2040_Flash_Init(whal_Flash *flashDev);

/*
 * @brief Forget the boot ROM functions.
 *
 * @param flashDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Flash_Deinit(whal_Flash *flashDev);

/*
 * @brief No operation: the flash has no controller lock. Write protection
 * of the flash chip itself is left to the board.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Flash_Lock(whal_Flash *flashDev, size_t addr, size_t len);

/*
 * @brief No operation, see whal_Rp2040_Flash_Lock().
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Flash_Unlock(whal_Flash *flashDev, size_t addr, size_t len);

/*
 * @brief Copy from the XIP window.
 *
 * @retval WHAL_SUCCESS Read completed.
 * @retval WHAL_EINVAL  Null pointer or range outside the flash.
 */
whal_Error whal_Rp2040_Flash_Read(whal_Flash *flashDev, size_t addr, void *data,
                                  size_t dataSz);

/*
 * @brief Program dataSz bytes at addr, one 256-byte page at a time.
 *
 * @retval WHAL_SUCCESS Programmed.
 * @retval WHAL_EINVAL  Null pointer, range outside the flash, or not
 *                      initialized.
 */
whal_Error whal_Rp2040_Flash_Write(whal_Flash *flashDev, size_t addr,
                                   const void *data, size_t dataSz);

/*
 * @brief Erase every 4 KB sector that overlaps [addr, addr + dataSz).
 *
 * Aligned 64 KB runs use the block erase command.
 *
 * @retval WHAL_SUCCESS Erased.
 * @retval WHAL_EINVAL  Range outside the flash, or not initialized.
 */
whal_Error whal_Rp2040_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                   size_t dataSz);
#endif /* !WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING */

/*
 * @brief Switch XIP to Fast Read Quad I/O (EBh) in continuous read mode at
 * clk_sys / baudDiv, for a W25Q-compatible flash.
 *
 * Four data lines and no command byte per access: about twice the code
 * fetch rate of the 03h boot2 setup. The mode is kept across erase and
 * program. If XIP is already in this mode (set by an earlier boot stage),
 * only the setting is recorded. Call after Init.
 *
 * @param flashDev Ignored (single instance).
 * @param baudDiv  SCK divider: even, 2 to 65534. 4 gives 31 MHz at 125 MHz.
 *
 * @retval WHAL_SUCCESS  Quad XIP active.
 * @retval WHAL_EINVAL   Bad divider, or not initialized.
 * @retval WHAL_ENOTSUP  The flash Quad Enable bit (SR2 QE, non-volatile)
 *                       is clear; XIP stays in 03h mode. The bit is not
 *                       written by this driver.
 */
whal_Error whal_Rp2040_Flash_Ext_SetQuadXip(whal_Flash *flashDev,
                                           uint32_t baudDiv);

#endif /* WHAL_RP2040_FLASH_H */
