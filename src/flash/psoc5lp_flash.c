/* psoc5lp_flash.c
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
#include "wolfHAL_board.h" /* provides WHAL_CFG_PSOC5LP_FLASH_DEV initializer */
#include <wolfHAL/flash/psoc5lp_flash.h>
#include <wolfHAL/flash/flash.h>
#include <wolfHAL/error.h>

/* SPC command interface */
#define SPC_CPU_DATA        0x40004720
#define SPC_SR              0x40004722
#define CACHE_CC_CTL        0x40004800
#define PANTHER_WAITPIPE    0x40080004

#define SPC_SR_DATA_READY   0x01
#define SPC_SR_IDLE         0x02
#define SPC_SR_STATUS_Pos   2
#define CC_CTL_FLUSH        0x0004
#define WAITPIPE_BYPASS     0x01

#define SPC_KEY1            0xB6
#define SPC_KEY2            0xD3
#define SPC_CMD_LD_ROW      0x02
#define SPC_CMD_WR_ROW      0x05
#define SPC_CMD_ER_SECTOR   0x08
#define SPC_CMD_GET_TEMP    0x0E
#define SPC_TEMP_SAMPLES    1

#define ROW_SZ              WHAL_PSOC5LP_FLASH_ROW_SZ
#define CFG_ROW_SZ          32
#define ARRAY_SZ            0x10000
#define ARRAY_CFG_SZ        0x2000

#define REG8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define REG16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define REG32(a) (*(volatile uint32_t *)(uintptr_t)(a))

#ifdef WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING
#define whal_Psoc5lp_Flash_Init   whal_Flash_Init
#define whal_Psoc5lp_Flash_Deinit whal_Flash_Deinit
#define whal_Psoc5lp_Flash_Lock   whal_Flash_Lock
#define whal_Psoc5lp_Flash_Unlock whal_Flash_Unlock
#define whal_Psoc5lp_Flash_Read   whal_Flash_Read
#define whal_Psoc5lp_Flash_Write  whal_Flash_Write
#define whal_Psoc5lp_Flash_Erase  whal_Flash_Erase
#endif /* WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING */

const whal_Flash whal_Psoc5lp_Flash_Dev = WHAL_CFG_PSOC5LP_FLASH_DEV;

/* Row data followed by its configuration bytes, as Load Row takes them */
static uint8_t g_rowBuf[ROW_SZ + CFG_ROW_SZ];

static const whal_Psoc5lp_Flash_Cfg *Psoc5lp_Flash_Cfg(void)
{
    return (const whal_Psoc5lp_Flash_Cfg *)whal_Psoc5lp_Flash_Dev.cfg;
}

static int Psoc5lp_Flash_InRange(const whal_Psoc5lp_Flash_Cfg *cfg,
                                 size_t addr, size_t len)
{
    return addr >= cfg->startAddr && len <= cfg->size &&
           addr - cfg->startAddr <= cfg->size - len;
}

static whal_Error Psoc5lp_Spc_WaitIdle(whal_Timeout *timeout)
{
    uint8_t sr;

    (void)timeout;
    WHAL_TIMEOUT_START(timeout);
    while (!((sr = REG8(SPC_SR)) & SPC_SR_IDLE)) {
        if (WHAL_TIMEOUT_EXPIRED(timeout))
            return WHAL_ETIMEOUT;
    }
    return (sr >> SPC_SR_STATUS_Pos) ? WHAL_EHARDWARE : WHAL_SUCCESS;
}

static whal_Error Psoc5lp_Spc_WaitData(whal_Timeout *timeout)
{
    uint8_t sr;

    (void)timeout;
    WHAL_TIMEOUT_START(timeout);
    while (!((sr = REG8(SPC_SR)) & SPC_SR_DATA_READY)) {
        if (sr & SPC_SR_IDLE)
            return WHAL_EHARDWARE;
        if (WHAL_TIMEOUT_EXPIRED(timeout))
            return WHAL_ETIMEOUT;
    }
    return WHAL_SUCCESS;
}

/* Send the key sequence and command; the SPC leaves idle once it has
 * accepted it. */
static whal_Error Psoc5lp_Spc_Start(uint8_t cmd, whal_Timeout *timeout)
{
    whal_Error err;

    err = Psoc5lp_Spc_WaitIdle(timeout);
    if (err == WHAL_ETIMEOUT)
        return err;
    REG8(SPC_CPU_DATA) = SPC_KEY1;
    REG8(SPC_CPU_DATA) = (uint8_t)(SPC_KEY2 + cmd);
    REG8(SPC_CPU_DATA) = cmd;
    if (REG8(SPC_SR) & SPC_SR_IDLE)
        return WHAL_EHARDWARE;
    return WHAL_SUCCESS;
}

/* The SPC needs the CPU's flash wait pipeline in place while it runs
 * (PSoC 5LP TRM, SPC chapter). Returns the bypass state to restore. */
static uint32_t Psoc5lp_Spc_Lock(void)
{
    uint32_t bypass = REG32(PANTHER_WAITPIPE) & WAITPIPE_BYPASS;

    if (bypass) {
        REG32(PANTHER_WAITPIPE) &= ~WAITPIPE_BYPASS;
        __asm__ volatile ("nop\n\tnop\n\tnop");
    }
    return bypass;
}

static void Psoc5lp_Spc_Unlock(uint32_t bypass)
{
    /* After a timeout the SPC may still be running */
    if (bypass && (REG8(SPC_SR) & SPC_SR_IDLE)) {
        REG32(PANTHER_WAITPIPE) |= WAITPIPE_BYPASS;
        __asm__ volatile ("nop\n\tnop\n\tnop");
    }
    REG16(CACHE_CC_CTL) |= CC_CTL_FLUSH;
    (void)REG16(CACHE_CC_CTL);
    __asm__ volatile ("isb" ::: "memory");
}

static whal_Error Psoc5lp_Spc_GetTemp(uint8_t temp[2], whal_Timeout *timeout)
{
    whal_Error err;
    int i;

    err = Psoc5lp_Spc_Start(SPC_CMD_GET_TEMP, timeout);
    if (err)
        return err;
    REG8(SPC_CPU_DATA) = SPC_TEMP_SAMPLES;
    for (i = 0; i < 2; i++) {
        err = Psoc5lp_Spc_WaitData(timeout);
        if (err)
            return err;
        temp[i] = REG8(SPC_CPU_DATA);
    }
    return Psoc5lp_Spc_WaitIdle(timeout);
}

static whal_Error Psoc5lp_Spc_WriteRow(uint8_t array, uint8_t row,
                                       const uint8_t temp[2],
                                       whal_Timeout *timeout)
{
    whal_Error err;
    size_t i;

    err = Psoc5lp_Spc_Start(SPC_CMD_LD_ROW, timeout);
    if (err)
        return err;
    REG8(SPC_CPU_DATA) = array;
    for (i = 0; i < sizeof(g_rowBuf); i++)
        REG8(SPC_CPU_DATA) = g_rowBuf[i];
    err = Psoc5lp_Spc_WaitIdle(timeout);
    if (err)
        return err;

    err = Psoc5lp_Spc_Start(SPC_CMD_WR_ROW, timeout);
    if (err)
        return err;
    REG8(SPC_CPU_DATA) = array;
    REG8(SPC_CPU_DATA) = 0; /* row number, high byte */
    REG8(SPC_CPU_DATA) = row;
    REG8(SPC_CPU_DATA) = temp[0];
    REG8(SPC_CPU_DATA) = temp[1];
    return Psoc5lp_Spc_WaitIdle(timeout);
}

whal_Error whal_Psoc5lp_Flash_Init(whal_Flash *flashDev)
{
    const whal_Psoc5lp_Flash_Cfg *cfg = Psoc5lp_Flash_Cfg();

    (void)flashDev;

    /* The SPC array numbers count from the start of flash */
    if (!cfg || cfg->size == 0 || cfg->size % ARRAY_SZ ||
        cfg->startAddr != 0)
        return WHAL_EINVAL;
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Flash_Deinit(whal_Flash *flashDev)
{
    (void)flashDev;
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Flash_Lock(whal_Flash *flashDev, size_t addr,
                                   size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Flash_Unlock(whal_Flash *flashDev, size_t addr,
                                     size_t len)
{
    (void)flashDev;
    (void)addr;
    (void)len;
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Flash_Read(whal_Flash *flashDev, size_t addr,
                                   void *data, size_t dataSz)
{
    const whal_Psoc5lp_Flash_Cfg *cfg = Psoc5lp_Flash_Cfg();
    const volatile uint8_t *src = (const volatile uint8_t *)addr;
    uint8_t *dst = data;
    size_t i;

    (void)flashDev;

    if (!data || !Psoc5lp_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;
    for (i = 0; i < dataSz; i++)
        dst[i] = src[i];
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Flash_Write(whal_Flash *flashDev, size_t addr,
                                    const void *data, size_t dataSz)
{
    const whal_Psoc5lp_Flash_Cfg *cfg = Psoc5lp_Flash_Cfg();
    const uint8_t *src = data;
    const volatile uint8_t *p;
    whal_Error err = WHAL_SUCCESS;
    uint8_t temp[2] = { 0, 0 };
    uint32_t bypass;
    size_t rowAddr;
    size_t off;
    size_t n;
    size_t i;

    (void)flashDev;

    if (!data || !Psoc5lp_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;
    if (dataSz == 0)
        return WHAL_SUCCESS;

    bypass = Psoc5lp_Spc_Lock();
    err = Psoc5lp_Spc_GetTemp(temp, cfg->timeout);

    while (!err && dataSz) {
        rowAddr = addr & ~(size_t)(ROW_SZ - 1);
        off = addr - rowAddr;
        n = ROW_SZ - off;
        if (n > dataSz)
            n = dataSz;

        p = (const volatile uint8_t *)rowAddr;
        for (i = 0; i < ROW_SZ; i++)
            g_rowBuf[i] = p[i];
        for (i = 0; i < n; i++)
            g_rowBuf[off + i] = src[i];
        off = rowAddr - cfg->startAddr;
        p = (const volatile uint8_t *)(cfg->cfgBase +
            (off / ARRAY_SZ) * ARRAY_CFG_SZ +
            ((off % ARRAY_SZ) / ROW_SZ) * CFG_ROW_SZ);
        for (i = 0; i < CFG_ROW_SZ; i++)
            g_rowBuf[ROW_SZ + i] = p[i];

        err = Psoc5lp_Spc_WriteRow((uint8_t)(off / ARRAY_SZ),
                                   (uint8_t)((off % ARRAY_SZ) / ROW_SZ),
                                   temp, cfg->timeout);
        addr += n;
        src += n;
        dataSz -= n;
    }

    Psoc5lp_Spc_Unlock(bypass);
    return err;
}

whal_Error whal_Psoc5lp_Flash_Erase(whal_Flash *flashDev, size_t addr,
                                    size_t dataSz)
{
    const whal_Psoc5lp_Flash_Cfg *cfg = Psoc5lp_Flash_Cfg();
    whal_Error err = WHAL_SUCCESS;
    uint32_t bypass;
    size_t off;
    size_t end;

    (void)flashDev;

    if (!Psoc5lp_Flash_InRange(cfg, addr, dataSz))
        return WHAL_EINVAL;
    if (dataSz == 0)
        return WHAL_SUCCESS;

    off = addr - cfg->startAddr;
    end = off + dataSz;
    off -= off % WHAL_PSOC5LP_FLASH_SECTOR_SZ;

    bypass = Psoc5lp_Spc_Lock();
    for (; !err && off < end; off += WHAL_PSOC5LP_FLASH_SECTOR_SZ) {
        err = Psoc5lp_Spc_Start(SPC_CMD_ER_SECTOR, cfg->timeout);
        if (err)
            break;
        REG8(SPC_CPU_DATA) = (uint8_t)(off / ARRAY_SZ);
        REG8(SPC_CPU_DATA) =
            (uint8_t)((off % ARRAY_SZ) / WHAL_PSOC5LP_FLASH_SECTOR_SZ);
        err = Psoc5lp_Spc_WaitIdle(cfg->timeout);
    }
    Psoc5lp_Spc_Unlock(bypass);
    return err;
}

#ifndef WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING
const whal_FlashDriver whal_Psoc5lp_Flash_Driver = {
    .Init = whal_Psoc5lp_Flash_Init,
    .Deinit = whal_Psoc5lp_Flash_Deinit,
    .Lock = whal_Psoc5lp_Flash_Lock,
    .Unlock = whal_Psoc5lp_Flash_Unlock,
    .Read = whal_Psoc5lp_Flash_Read,
    .Write = whal_Psoc5lp_Flash_Write,
    .Erase = whal_Psoc5lp_Flash_Erase,
};
#endif /* !WHAL_CFG_PSOC5LP_FLASH_DIRECT_API_MAPPING */
