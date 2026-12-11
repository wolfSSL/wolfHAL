/* test_psoc5lp_flash.c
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
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/flash/psoc5lp_flash.h>
#include "wolfHAL_board.h"
#include "test.h"

#define ROW_SZ WHAL_PSOC5LP_FLASH_ROW_SZ
#define CFG_SZ 32

#define SPC_DATA (*(volatile uint8_t *)0x40004720)
#define SPC_SR   (*(volatile uint8_t *)0x40004722)

static uint8_t g_buf[3 * ROW_SZ];

static void EraseTestSector(void)
{
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    BOARD_FLASH_SECTOR_SZ), WHAL_SUCCESS);
}

static const volatile uint8_t *RowCfg(size_t addr)
{
    return (const volatile uint8_t *)(WHAL_PSOC5LP_FLASH_CFG_BASE +
        (addr / 0x10000) * 0x2000 + ((addr % 0x10000) / ROW_SZ) * CFG_SZ);
}

/* Erase leaves 0x00 in every data byte of the sector */
static void Test_Flash_EraseValue(void)
{
    const volatile uint8_t *p =
        (const volatile uint8_t *)BOARD_FLASH_TEST_ADDR;
    size_t i;

    EraseTestSector();
    for (i = 0; i < BOARD_FLASH_SECTOR_SZ; i++) {
        if (p[i] != 0x00)
            break;
    }
    WHAL_ASSERT_EQ(i, BOARD_FLASH_SECTOR_SZ);
}

/* A one-byte write rewrites a whole row; the other bytes must keep what
 * was there, and the neighbouring rows stay erased. */
static void Test_Flash_OneByteKeepsRow(void)
{
    const size_t row = BOARD_FLASH_TEST_ADDR + ROW_SZ;
    const uint8_t val = 0x7E;
    size_t i;

    EraseTestSector();
    for (i = 0; i < ROW_SZ; i++)
        g_buf[i] = (i == 100) ? 0x00 : (uint8_t)(0xA0 ^ (i & 0x0F));
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, row, g_buf, ROW_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, row + 100, &val, 1),
                   WHAL_SUCCESS);

    g_buf[100] = val;
    WHAL_ASSERT_MEM_EQ((const uint8_t *)row, g_buf, ROW_SZ);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(row - 1), 0x00);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(row + ROW_SZ), 0x00);
}

/* Erase clears the whole of every sector the range touches, and no other */
static void Test_Flash_EraseUnaligned(void)
{
    const size_t base = BOARD_FLASH_TEST_ADDR - BOARD_FLASH_SECTOR_SZ;
    const size_t next = BOARD_FLASH_TEST_ADDR;
    const uint8_t val = 0x7E;

    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, base, &val, 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, next, &val, 1),
                   WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, base + 100, 0),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)base, val);

    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, next - 1, 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)base, 0x00);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)next, val);

    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, base, &val, 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, next - 1, 2),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)base, 0x00);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)next, 0x00);
}

/* Run one SPC command, with its parameters and, for Load Row, a fill byte
 * per row byte and the configuration bytes */
static int Spc(uint8_t cmd, const uint8_t *param, size_t paramSz,
               const uint8_t *cfg)
{
    size_t i;

    SPC_DATA = 0xB6;
    SPC_DATA = (uint8_t)(0xD3 + cmd);
    SPC_DATA = cmd;
    for (i = 0; i < paramSz; i++)
        SPC_DATA = param[i];
    if (cfg) {
        for (i = 0; i < ROW_SZ; i++)
            SPC_DATA = 0x5A;
        for (i = 0; i < CFG_SZ; i++)
            SPC_DATA = cfg[i];
    }
    while (!(SPC_SR & 0x02))
        ;
    return SPC_SR >> 2;
}

/* A row write reloads the row's configuration bytes unchanged. The driver
 * never sets them, so the test puts them there. */
static void Test_Flash_KeepsRowConfig(void)
{
    const size_t row = BOARD_FLASH_TEST_ADDR + 2 * ROW_SZ;
    const uint8_t array = (uint8_t)(row / 0x10000);
    /* Array, row (high, low), and the sign and value of 25 C */
    const uint8_t wr[] = {
        array, 0, (uint8_t)((row % 0x10000) / ROW_SZ), 1, 25
    };
    uint8_t cfg[CFG_SZ];
    size_t i;

    EraseTestSector();
    for (i = 0; i < CFG_SZ; i++)
        cfg[i] = (uint8_t)(0xC1 + i);
    WHAL_ASSERT_EQ(Spc(0x02, &array, 1, cfg), 0);
    WHAL_ASSERT_EQ(Spc(0x05, wr, sizeof(wr), NULL), 0);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)RowCfg(row), cfg, CFG_SZ);

    for (i = 0; i < ROW_SZ; i++)
        g_buf[i] = (uint8_t)i;
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, row, g_buf, ROW_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)row, g_buf, ROW_SZ);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)RowCfg(row), cfg, CFG_SZ);
}

/* Flash starts at address 0, which is NULL, so take the source from past
 * the vector table; volatile keeps GCC from bounds-checking a constant
 * address */
static volatile uintptr_t g_srcAddr = BOARD_FLASH_START_ADDR + 0x100;

/* The source is the running image; unaligned at both ends */
static void Test_Flash_SourceInFlash(void)
{
    const uint8_t *src = (const uint8_t *)g_srcAddr;
    const size_t dst = BOARD_FLASH_TEST_ADDR + ROW_SZ - 3;
    const size_t len = 2 * ROW_SZ + 10;

    EraseTestSector();
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, dst, src, len),
                   WHAL_SUCCESS);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)dst, src, len);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst - 1), 0x00);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst + len), 0x00);
    EraseTestSector();
}

void whal_Test_Flash_Platform(void)
{
    WHAL_TEST(Test_Flash_EraseValue);
    WHAL_TEST(Test_Flash_EraseUnaligned);
    WHAL_TEST(Test_Flash_OneByteKeepsRow);
    WHAL_TEST(Test_Flash_KeepsRowConfig);
    WHAL_TEST(Test_Flash_SourceInFlash);
}
