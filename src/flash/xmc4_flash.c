/* xmc4_flash.c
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

#include <stdint.h>
#include <string.h>
#include "wolfHAL_board.h"  /* provides WHAL_CFG_XMC4_FLASH_DEV initializer */
#include <wolfHAL/flash/xmc4_flash.h>
#include <wolfHAL/flash/flash.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>

/* FLASH0 module and prefetch unit (XMC4700 RM 8.7) */
#define FLASH0_BASE         0x58001000UL
#define FLASH0_FSR          0x58002010UL
#define FLASH0_FCON_REG     0x1014
#define FCON_WSPFLASH_Msk   0xFUL
#define PREF_PCON           0x58004000UL
#define PREF_PCON_IINV_Msk  (1UL << 1)

#define FSR_PBUSY_Msk       (1UL << 0)
#define FSR_PFPAGE_Msk      (1UL << 6)
#define FSR_PFOPER_Msk      (1UL << 8)
#define FSR_SQER_Msk        (1UL << 10)
#define FSR_PROER_Msk       (1UL << 11)
#define FSR_VER_Msk         (1UL << 31)
#define FSR_ERR_Msk         (FSR_PFOPER_Msk | FSR_SQER_Msk | FSR_PROER_Msk | \
                             FSR_VER_Msk)

/* Command sequence offsets from the uncached flash base (RM Table 8-6) */
#define CMD_5554            0x5554UL
#define CMD_AAA8            0xAAA8UL
#define CMD_55F0            0x55F0UL
#define CMD_55F4            0x55F4UL

#define SECTOR_SMALL_SZ     0x4000UL     /* S0-S7 */
#define SECTOR_MID_START    0x20000UL    /* S8, 128 KB */
#define SECTOR_LARGE_START  0x40000UL    /* S9 and up, 256 KB */
#define SECTOR_LARGE_SZ     0x40000UL
#define XMC4_PFLASH_BASE    0x0C000000UL

/* Bounded spin while interrupts are off: well past the 256 KB sector erase
 * time at 144 MHz. */
#define FLASH_BUSY_SPIN     0x20000000UL

#define SCB_AIRCR           0xE000ED0CUL
#define SCB_AIRCR_SYSRESET  0x05FA0004UL /* VECTKEY | SYSRESETREQ */

/* XMC4700 SRAM: PSRAM 0x1FFE8000 up to the end of DSRAM2 */
#define SRAM_START          0x1FFE8000UL
#define SRAM_END            0x20040000UL

#ifndef WHAL_CFG_XMC4_FLASH_RAMFUNC
#error "wolfHAL_board.h must define WHAL_CFG_XMC4_FLASH_RAMFUNC"
#endif
#define RAMFUNC WHAL_CFG_XMC4_FLASH_RAMFUNC

#ifdef WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING
#define whal_Xmc4_Flash_Init    whal_Flash_Init
#define whal_Xmc4_Flash_Deinit  whal_Flash_Deinit
#define whal_Xmc4_Flash_Lock    whal_Flash_Lock
#define whal_Xmc4_Flash_Unlock  whal_Flash_Unlock
#define whal_Xmc4_Flash_Read    whal_Flash_Read
#define whal_Xmc4_Flash_Write   whal_Flash_Write
#define whal_Xmc4_Flash_Erase   whal_Flash_Erase
#endif /* WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING */

const whal_Flash whal_Xmc4_Flash_Dev = WHAL_CFG_XMC4_FLASH_DEV;

#define XMC4_FLASH_OP_ERASE 0
#define XMC4_FLASH_OP_WRITE 1

static uint32_t g_page[WHAL_XMC4_FLASH_PAGE_SZ / sizeof(uint32_t)];

static RAMFUNC void Xmc4_Flash_Cmd(uintptr_t base, uint32_t off, uint32_t v)
{
    *(volatile uint32_t *)(base + off) = v;
}

/* Runs from RAM: no flash access from here until PBUSY clears. Returns the
 * final FSR, or 0xFFFFFFFF if the controller never went idle. */
static RAMFUNC uint32_t Xmc4_Flash_RamOp(uintptr_t base, uintptr_t addr,
                                         int op)
{
    volatile uint32_t *fsr = (volatile uint32_t *)FLASH0_FSR;
    uint32_t primask, status, spin;
    unsigned int i;

    __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");

    Xmc4_Flash_Cmd(base, CMD_5554, 0xF5);   /* clear status */
    if (op == XMC4_FLASH_OP_WRITE) {
        Xmc4_Flash_Cmd(base, CMD_5554, 0x50);   /* enter page mode */
        for (spin = FLASH_BUSY_SPIN; (*fsr & FSR_PBUSY_Msk) && spin; spin--)
            ;
        if ((*fsr & (FSR_PBUSY_Msk | FSR_PFPAGE_Msk | FSR_SQER_Msk)) !=
            FSR_PFPAGE_Msk) {
            status = *fsr | FSR_SQER_Msk;
            goto out;
        }
        for (i = 0; i < WHAL_XMC4_FLASH_PAGE_SZ / sizeof(uint32_t); i += 2) {
            Xmc4_Flash_Cmd(base, CMD_55F0, g_page[i]);
            Xmc4_Flash_Cmd(base, CMD_55F4, g_page[i + 1]);
        }
        Xmc4_Flash_Cmd(base, CMD_5554, 0xAA);
        Xmc4_Flash_Cmd(base, CMD_AAA8, 0x55);
        Xmc4_Flash_Cmd(base, CMD_5554, 0xA0);
        Xmc4_Flash_Cmd(addr, 0, 0xAA);
    }
    else {
        Xmc4_Flash_Cmd(base, CMD_5554, 0xAA);
        Xmc4_Flash_Cmd(base, CMD_AAA8, 0x55);
        Xmc4_Flash_Cmd(base, CMD_5554, 0x80);
        Xmc4_Flash_Cmd(base, CMD_5554, 0xAA);
        Xmc4_Flash_Cmd(base, CMD_AAA8, 0x55);
        Xmc4_Flash_Cmd(addr, 0, 0x30);
    }

    for (spin = FLASH_BUSY_SPIN; (*fsr & FSR_PBUSY_Msk) && spin; spin--)
        ;
    status = spin ? *fsr : 0xFFFFFFFFUL;

out:
    if (status & FSR_ERR_Msk) {
        Xmc4_Flash_Cmd(base, CMD_5554, 0xF0);   /* reset to read */
        for (spin = FLASH_BUSY_SPIN; (*fsr & FSR_PBUSY_Msk) && spin; spin--)
            ;
        /* Returning would fetch from a flash that cannot be read */
        if (*fsr & FSR_PBUSY_Msk) {
            __asm__ volatile("dsb" ::: "memory");
            *(volatile uint32_t *)SCB_AIRCR = SCB_AIRCR_SYSRESET;
            for (;;)
                ;
        }
    }
    *(volatile uint32_t *)PREF_PCON |= PREF_PCON_IINV_Msk;
    __asm__ volatile("dsb\n isb\n msr primask, %0" :: "r"(primask) : "memory");
    return status;
}

static whal_Error Xmc4_Flash_Status(uint32_t status)
{
    if (status == 0xFFFFFFFFUL)
        return WHAL_ETIMEOUT;
    if (status & FSR_ERR_Msk)
        return WHAL_EHARDWARE;
    return WHAL_SUCCESS;
}

static int Xmc4_Flash_InRam(uintptr_t addr)
{
    return addr >= SRAM_START && addr < SRAM_END;
}

static int Xmc4_Flash_InRange(const whal_Xmc4_Flash_Cfg *cfg, size_t addr,
                              size_t len)
{
    return addr >= cfg->startAddr && len <= cfg->size &&
           addr - cfg->startAddr <= cfg->size - len;
}

/* Size of the physical sector that starts at flash offset off, or 0 if
 * off is not the start of one. */
static size_t Xmc4_Flash_SectorSize(size_t off)
{
    if (off < SECTOR_MID_START)
        return (off % SECTOR_SMALL_SZ) == 0 ? SECTOR_SMALL_SZ : 0;
    if (off < SECTOR_LARGE_START)
        return off == SECTOR_MID_START ? SECTOR_LARGE_START - SECTOR_MID_START
                                       : 0;
    return (off % SECTOR_LARGE_SZ) == 0 ? SECTOR_LARGE_SZ : 0;
}

whal_Error whal_Xmc4_Flash_Ext_SetWaitStates(uint32_t waitStates)
{
    if (waitStates == 0 || waitStates > FCON_WSPFLASH_Msk)
        return WHAL_EINVAL;
    whal_Reg32_Update(FLASH0_BASE, FLASH0_FCON_REG, FCON_WSPFLASH_Msk,
                      waitStates);
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Init(whal_Flash *flashDev)
{
    const whal_Xmc4_Flash_Cfg *cfg =
        (const whal_Xmc4_Flash_Cfg *)whal_Xmc4_Flash_Dev.cfg;

    (void)flashDev;

    if (!cfg || cfg->startAddr != XMC4_PFLASH_BASE || cfg->size == 0 ||
        (cfg->size % SECTOR_LARGE_SZ) != 0) {
        return WHAL_EINVAL;
    }
    /* A RAMFUNC or linker script that leaves these in flash would fault on
     * the first erase or program. */
    if (!Xmc4_Flash_InRam((uintptr_t)Xmc4_Flash_RamOp) ||
        !Xmc4_Flash_InRam((uintptr_t)Xmc4_Flash_Cmd)) {
        return WHAL_EHARDWARE;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Deinit(whal_Flash *flashDev)
{
    (void)flashDev;
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Lock(whal_Flash *flashDev, size_t addr, size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Unlock(whal_Flash *flashDev, size_t addr,
                                  size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Read(whal_Flash *flashDev, size_t addr, void *data,
                                size_t dataSz)
{
    const whal_Xmc4_Flash_Cfg *cfg =
        (const whal_Xmc4_Flash_Cfg *)whal_Xmc4_Flash_Dev.cfg;

    (void)flashDev;

    if (!data || !Xmc4_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;
    memcpy(data, (const void *)addr, dataSz);
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Write(whal_Flash *flashDev, size_t addr,
                                 const void *data, size_t dataSz)
{
    const whal_Xmc4_Flash_Cfg *cfg =
        (const whal_Xmc4_Flash_Cfg *)whal_Xmc4_Flash_Dev.cfg;
    const uint8_t *src = data;
    size_t page, off, len;
    whal_Error err;

    (void)flashDev;

    if (!data || !Xmc4_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;

    while (dataSz > 0) {
        page = addr & ~(size_t)(WHAL_XMC4_FLASH_PAGE_SZ - 1);
        off = addr - page;
        len = WHAL_XMC4_FLASH_PAGE_SZ - off;
        if (len > dataSz)
            len = dataSz;
        /* Stage in RAM: the source may be in the flash being written. */
        memset(g_page, 0, sizeof(g_page));
        memcpy((uint8_t *)g_page + off, src, len);
        err = Xmc4_Flash_Status(Xmc4_Flash_RamOp(cfg->startAddr, page,
                                                 XMC4_FLASH_OP_WRITE));
        if (err)
            return err;
        addr += len;
        src += len;
        dataSz -= len;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                 size_t dataSz)
{
    const whal_Xmc4_Flash_Cfg *cfg =
        (const whal_Xmc4_Flash_Cfg *)whal_Xmc4_Flash_Dev.cfg;
    size_t off, end, secSz = 0;
    whal_Error err;

    (void)flashDev;

    if (!Xmc4_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;

    off = addr - cfg->startAddr;
    end = off + dataSz;
    /* Validate the whole range before erasing anything. */
    for (size_t o = off; o < end; o += secSz) {
        secSz = Xmc4_Flash_SectorSize(o);
        if (secSz == 0 || o + secSz > end)
            return WHAL_EINVAL;
    }
    for (; off < end; off += secSz) {
        secSz = Xmc4_Flash_SectorSize(off);
        err = Xmc4_Flash_Status(Xmc4_Flash_RamOp(cfg->startAddr,
                                                 cfg->startAddr + off,
                                                 XMC4_FLASH_OP_ERASE));
        if (err)
            return err;
    }
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING
const whal_FlashDriver whal_Xmc4_Flash_Driver = {
    .Init = whal_Xmc4_Flash_Init,
    .Deinit = whal_Xmc4_Flash_Deinit,
    .Lock = whal_Xmc4_Flash_Lock,
    .Unlock = whal_Xmc4_Flash_Unlock,
    .Read = whal_Xmc4_Flash_Read,
    .Write = whal_Xmc4_Flash_Write,
    .Erase = whal_Xmc4_Flash_Erase,
};
#endif /* !WHAL_CFG_XMC4_FLASH_DIRECT_API_MAPPING */
