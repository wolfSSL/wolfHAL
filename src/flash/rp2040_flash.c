/* rp2040_flash.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_RP2040_FLASH_DEV initializer */
#include <wolfHAL/flash/rp2040_flash.h>
#include <wolfHAL/flash/flash.h>
#include <wolfHAL/error.h>

/* Boot ROM: 16-bit pointers to the public function table and to the
 * table lookup routine (RP2040 datasheet 2.8.3). */
#define ROM_FUNC_TABLE_PTR  0x14
#define ROM_LOOKUP_PTR      0x18
#define ROM_CODE(a, b)      ((uint32_t)(a) | ((uint32_t)(b) << 8))

#define BOOT2_SZ            256
#define SRAM_START          0x20000000
#define SRAM_END            0x20042000
#define FLASH_BLOCK_SZ      0x10000
#define FLASH_BLOCK_ERASE   0xD8

/* XIP SSI (RP2040 datasheet 4.10.13) */
#define SSI_BASE            0x18000000
#define SSI_CTRLR0          0x00
#define SSI_CTRLR1          0x04
#define SSI_SSIENR          0x08
#define SSI_SER             0x10
#define SSI_BAUDR           0x14
#define SSI_SR              0x28
#define SSI_DR0             0x60
#define SSI_RX_SAMPLE_DLY   0xF0
#define SSI_SPI_CTRLR0      0xF4
#define SSI_SR_BUSY         (1UL << 0)
#define SSI_SR_TFE          (1UL << 2)
#define SSI_SR_RFNE         (1UL << 3)
/* CTRLR0: frame format (21), data frame size - 1 (16), transfer mode (8) */
#define CTRLR0_STD_8BIT     (7UL << 16)
#define CTRLR0_STD_READ     ((31UL << 16) | (3UL << 8))
#define CTRLR0_QUAD_READ    ((2UL << 21) | (31UL << 16) | (3UL << 8))
/* SPI_CTRLR0: XIP command (24), wait cycles (11), instruction length (8),
 * address length in nibbles (2), transfer type (0) */
#define SPI_CTRLR0_ADDR32   (8UL << 2)
#define SPI_CTRLR0_INST8    (2UL << 8)
#define SPI_CTRLR0_WAIT4    (4UL << 11)
#define SPI_CTRLR0_CMD_STD_ADDR_QUAD 1UL
#define SPI_CTRLR0_ALL_QUAD 2UL
#define SPI_CTRLR0_CFG_Msk  0x00FFFFFFUL
/* 03h read as boot2 sets it up */
#define SPI_CTRLR0_READ_03H 0x03000218UL
#define BAUDR_READ_03H      4UL

#define FLASH_CMD_READ_SR2  0x35
#define FLASH_SR2_QE        0x02
#define FLASH_CMD_QUAD_READ 0xEB
/* Mode bits after the address that keep the flash in continuous read. */
#define FLASH_MODE_CONTINUOUS 0xA0UL
#define QUAD_XIP            ((FLASH_MODE_CONTINUOUS << 24) | \
                             SPI_CTRLR0_ADDR32 | SPI_CTRLR0_WAIT4 | \
                             SPI_CTRLR0_ALL_QUAD)

/* Plain volatile access: whal_Reg32_* may be emitted out of line, in
 * flash, and nothing in flash may run while XIP is off. */
#define SSI(reg) (*(volatile uint32_t *)(SSI_BASE + (reg)))

#define RAMFUNC __attribute__((section(".ramfunc"), noinline))

#ifdef WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING
#define whal_Rp2040_Flash_Init   whal_Flash_Init
#define whal_Rp2040_Flash_Deinit whal_Flash_Deinit
#define whal_Rp2040_Flash_Lock   whal_Flash_Lock
#define whal_Rp2040_Flash_Unlock whal_Flash_Unlock
#define whal_Rp2040_Flash_Read   whal_Flash_Read
#define whal_Rp2040_Flash_Write  whal_Flash_Write
#define whal_Rp2040_Flash_Erase  whal_Flash_Erase
#endif /* WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING */

const whal_Flash whal_Rp2040_Flash_Dev = WHAL_CFG_RP2040_FLASH_DEV;

typedef void *(*Rp2040_RomLookup)(uint16_t *table, uint32_t code);
typedef void (*Rp2040_RomVoid)(void);
typedef void (*Rp2040_RomErase)(uint32_t off, uint32_t count,
                                uint32_t blockSz, uint8_t blockCmd);
typedef void (*Rp2040_RomProgram)(uint32_t off, const uint8_t *data,
                                  uint32_t count);

/* Everything the RAM routine needs, all in RAM. */
static struct {
    Rp2040_RomVoid connect;
    Rp2040_RomVoid exitXip;
    Rp2040_RomErase erase;
    Rp2040_RomProgram program;
    Rp2040_RomVoid flushCache;
    Rp2040_RomVoid enterXip;
    uint32_t quadDiv;
} g_rom;

static uint32_t g_boot2[BOOT2_SZ / sizeof(uint32_t)];
static uint32_t g_page[WHAL_RP2040_FLASH_PAGE_SZ / sizeof(uint32_t)];

static void *Rp2040_Flash_RomFunc(uint32_t code)
{
    volatile uintptr_t tablePtr = ROM_FUNC_TABLE_PTR;
    volatile uintptr_t lookupPtr = ROM_LOOKUP_PTR;
    uint16_t *table = (uint16_t *)(uintptr_t)*(const uint16_t *)tablePtr;
    Rp2040_RomLookup lookup =
        (Rp2040_RomLookup)(uintptr_t)*(const uint16_t *)lookupPtr;

    return lookup(table, code);
}

/* Move XIP to quad continuous read at clk_sys / baudDiv. Returns 0 in quad
 * mode, or -1 with the 03h mode restored when the flash QE bit is clear. */
static RAMFUNC int Rp2040_Flash_RamQuad(uint32_t baudDiv)
{
    uint32_t primask;
    uint32_t sr2;
    int ret = 0;

    /* Already there: running the sequence again would send a serial
     * command to a flash expecting quad address bits. The XIP command
     * field reads back as zero, so it is not compared. */
    if (SSI(SSI_CTRLR0) == CTRLR0_QUAD_READ &&
        (SSI(SSI_SPI_CTRLR0) & SPI_CTRLR0_CFG_Msk) ==
        (QUAD_XIP & SPI_CTRLR0_CFG_Msk)) {
        return 0;
    }

    __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");
    SSI(SSI_SSIENR) = 0;
    SSI(SSI_SER) = 1;
    SSI(SSI_BAUDR) = baudDiv;
    SSI(SSI_RX_SAMPLE_DLY) = 1;
    SSI(SSI_CTRLR0) = CTRLR0_STD_8BIT;
    SSI(SSI_SSIENR) = 1;
    SSI(SSI_DR0) = FLASH_CMD_READ_SR2;
    SSI(SSI_DR0) = 0;
    while ((SSI(SSI_SR) & (SSI_SR_TFE | SSI_SR_BUSY)) != SSI_SR_TFE)
        ;
    (void)SSI(SSI_DR0);
    sr2 = SSI(SSI_DR0) & 0xFF;

    SSI(SSI_SSIENR) = 0;
    if ((sr2 & FLASH_SR2_QE) == 0) {
        SSI(SSI_BAUDR) = BAUDR_READ_03H;
        SSI(SSI_RX_SAMPLE_DLY) = 0;
        SSI(SSI_CTRLR0) = CTRLR0_STD_READ;
        SSI(SSI_SPI_CTRLR0) = SPI_CTRLR0_READ_03H;
        ret = -1;
    }
    else {
        /* One read with the command byte puts the flash in continuous
         * read mode... */
        SSI(SSI_CTRLR0) = CTRLR0_QUAD_READ;
        SSI(SSI_CTRLR1) = 0;
        SSI(SSI_SPI_CTRLR0) = SPI_CTRLR0_ADDR32 | SPI_CTRLR0_INST8 |
                              SPI_CTRLR0_WAIT4 | SPI_CTRLR0_CMD_STD_ADDR_QUAD;
        SSI(SSI_SSIENR) = 1;
        SSI(SSI_DR0) = FLASH_CMD_QUAD_READ;
        SSI(SSI_DR0) = FLASH_MODE_CONTINUOUS;
        while ((SSI(SSI_SR) & (SSI_SR_TFE | SSI_SR_BUSY)) != SSI_SR_TFE)
            ;
        while (SSI(SSI_SR) & SSI_SR_RFNE)
            (void)SSI(SSI_DR0);
        SSI(SSI_SSIENR) = 0;
        /* ...after which every XIP access is address and mode bits only. */
        SSI(SSI_SPI_CTRLR0) = QUAD_XIP;
    }
    SSI(SSI_SSIENR) = 1;
    __asm__ volatile("msr primask, %0" :: "r"(primask) : "memory");
    return ret;
}

/* data == NULL erases count bytes at off, else programs them. Nothing in
 * flash may be touched between exitXip and enterXip. */
static RAMFUNC void Rp2040_Flash_RamOp(uint32_t off, const uint8_t *data,
                                       uint32_t count)
{
    uint32_t primask;

    __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");
    g_rom.connect();
    g_rom.exitXip();
    if (data)
        g_rom.program(off, data, count);
    else
        g_rom.erase(off, count, FLASH_BLOCK_SZ, FLASH_BLOCK_ERASE);
    g_rom.flushCache();
    g_rom.enterXip();
    if (g_rom.quadDiv)
        (void)Rp2040_Flash_RamQuad(g_rom.quadDiv);
    __asm__ volatile("msr primask, %0" :: "r"(primask) : "memory");
}

static int Rp2040_Flash_InRam(uintptr_t addr)
{
    return addr >= SRAM_START && addr < SRAM_END;
}

static int Rp2040_Flash_InRange(const whal_Rp2040_Flash_Cfg *cfg, size_t addr,
                                size_t len)
{
    return addr >= cfg->startAddr && len <= cfg->size &&
           addr - cfg->startAddr <= cfg->size - len;
}

whal_Error whal_Rp2040_Flash_Init(whal_Flash *flashDev)
{
    const whal_Rp2040_Flash_Cfg *cfg =
        (const whal_Rp2040_Flash_Cfg *)whal_Rp2040_Flash_Dev.cfg;
    const volatile uint32_t *src;

    (void)flashDev;

    if (!cfg || cfg->size == 0 ||
        (cfg->size & (WHAL_RP2040_FLASH_SECTOR_SZ - 1)) != 0) {
        return WHAL_EINVAL;
    }

    /* A linker script without a .ramfunc rule leaves these in flash, where
     * they would fault the moment XIP is turned off. */
    if (!Rp2040_Flash_InRam((uintptr_t)Rp2040_Flash_RamOp) ||
        !Rp2040_Flash_InRam((uintptr_t)Rp2040_Flash_RamQuad)) {
        return WHAL_EHARDWARE;
    }

    g_rom.connect = (Rp2040_RomVoid)Rp2040_Flash_RomFunc(ROM_CODE('I', 'F'));
    g_rom.exitXip = (Rp2040_RomVoid)Rp2040_Flash_RomFunc(ROM_CODE('E', 'X'));
    g_rom.erase = (Rp2040_RomErase)Rp2040_Flash_RomFunc(ROM_CODE('R', 'E'));
    g_rom.program =
        (Rp2040_RomProgram)Rp2040_Flash_RomFunc(ROM_CODE('R', 'P'));
    g_rom.flushCache =
        (Rp2040_RomVoid)Rp2040_Flash_RomFunc(ROM_CODE('F', 'C'));
    if (!g_rom.connect || !g_rom.exitXip || !g_rom.erase || !g_rom.program ||
        !g_rom.flushCache) {
        g_rom.connect = 0;
        return WHAL_EHARDWARE;
    }

    src = (const volatile uint32_t *)cfg->startAddr;
    for (size_t i = 0; i < BOOT2_SZ / sizeof(uint32_t); i++)
        g_boot2[i] = src[i];
    g_rom.enterXip = (Rp2040_RomVoid)((uintptr_t)g_boot2 | 1);
    g_rom.quadDiv = 0;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Deinit(whal_Flash *flashDev)
{
    (void)flashDev;
    g_rom.connect = 0;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Lock(whal_Flash *flashDev, size_t addr, size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Unlock(whal_Flash *flashDev, size_t addr, size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Read(whal_Flash *flashDev, size_t addr, void *data,
                                  size_t dataSz)
{
    const whal_Rp2040_Flash_Cfg *cfg =
        (const whal_Rp2040_Flash_Cfg *)whal_Rp2040_Flash_Dev.cfg;
    const volatile uint8_t *src = (const volatile uint8_t *)addr;
    uint8_t *dst = (uint8_t *)data;

    (void)flashDev;

    if (!data || !Rp2040_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;

    for (size_t i = 0; i < dataSz; i++)
        dst[i] = src[i];
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Write(whal_Flash *flashDev, size_t addr,
                                   const void *data, size_t dataSz)
{
    const whal_Rp2040_Flash_Cfg *cfg =
        (const whal_Rp2040_Flash_Cfg *)whal_Rp2040_Flash_Dev.cfg;
    const uint8_t *src = (const uint8_t *)data;
    uint8_t *page = (uint8_t *)g_page;
    size_t off;
    size_t pad;
    size_t chunk;

    (void)flashDev;

    if (!data || !g_rom.connect || !Rp2040_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;

    off = addr - cfg->startAddr;
    while (dataSz > 0) {
        pad = off & (WHAL_RP2040_FLASH_PAGE_SZ - 1);
        chunk = WHAL_RP2040_FLASH_PAGE_SZ - pad;
        if (chunk > dataSz)
            chunk = dataSz;
        for (size_t i = 0; i < WHAL_RP2040_FLASH_PAGE_SZ; i++)
            page[i] = (i >= pad && i < pad + chunk) ? src[i - pad] : 0xFF;
        Rp2040_Flash_RamOp((uint32_t)(off - pad), page,
                           WHAL_RP2040_FLASH_PAGE_SZ);
        off += chunk;
        src += chunk;
        dataSz -= chunk;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                   size_t dataSz)
{
    const whal_Rp2040_Flash_Cfg *cfg =
        (const whal_Rp2040_Flash_Cfg *)whal_Rp2040_Flash_Dev.cfg;
    size_t start;
    size_t end;

    (void)flashDev;

    if (!g_rom.connect || dataSz == 0 ||
        !Rp2040_Flash_InRange(cfg, addr, dataSz)) {
        return WHAL_EINVAL;
    }

    start = (addr - cfg->startAddr) & ~(size_t)(WHAL_RP2040_FLASH_SECTOR_SZ - 1);
    end = (addr - cfg->startAddr + dataSz + WHAL_RP2040_FLASH_SECTOR_SZ - 1) &
          ~(size_t)(WHAL_RP2040_FLASH_SECTOR_SZ - 1);
    Rp2040_Flash_RamOp((uint32_t)start, 0, (uint32_t)(end - start));
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Flash_Ext_SetQuadXip(whal_Flash *flashDev,
                                           uint32_t baudDiv)
{
    (void)flashDev;

    if (!g_rom.connect || baudDiv < 2 || baudDiv > 65534 || (baudDiv & 1))
        return WHAL_EINVAL;
    if (Rp2040_Flash_RamQuad(baudDiv) != 0) {
        g_rom.quadDiv = 0;
        return WHAL_ENOTSUP;
    }
    g_rom.quadDiv = baudDiv;
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING
const whal_FlashDriver whal_Rp2040_Flash_Driver = {
    .Init = whal_Rp2040_Flash_Init,
    .Deinit = whal_Rp2040_Flash_Deinit,
    .Lock = whal_Rp2040_Flash_Lock,
    .Unlock = whal_Rp2040_Flash_Unlock,
    .Read = whal_Rp2040_Flash_Read,
    .Write = whal_Rp2040_Flash_Write,
    .Erase = whal_Rp2040_Flash_Erase,
};
#endif /* !WHAL_CFG_RP2040_FLASH_DIRECT_API_MAPPING */
