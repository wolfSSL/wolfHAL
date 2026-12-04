/* test_rp2040_flash.c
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
#include <wolfHAL/flash/rp2040_flash.h>
#include "wolfHAL_board.h"
#include "test.h"

#define PAGE_SZ WHAL_RP2040_FLASH_PAGE_SZ

static uint8_t g_buf[3 * PAGE_SZ];

static void EraseTestSector(void)
{
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    BOARD_FLASH_SECTOR_SZ), WHAL_SUCCESS);
}

/* A one-byte write programs a whole page; the other bytes must keep what
 * was there. */
static void Test_Flash_OneByteKeepsPage(void)
{
    const size_t page = BOARD_FLASH_TEST_ADDR + PAGE_SZ;
    const uint8_t val = 0x7E;
    size_t i;

    EraseTestSector();
    for (i = 0; i < PAGE_SZ; i++)
        g_buf[i] = (i == 100) ? 0xFF : (uint8_t)(0xA0 ^ (i & 0x0F));
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, page, g_buf, PAGE_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, page + 100, &val, 1),
                   WHAL_SUCCESS);

    g_buf[100] = val;
    WHAL_ASSERT_MEM_EQ((const uint8_t *)page, g_buf, PAGE_SZ);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(page - 1), 0xFF);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(page + PAGE_SZ), 0xFF);
}

/* The source is in XIP flash, which cannot be read while the ROM routine
 * runs: the driver must stage it in RAM first. Unaligned at both ends. */
static void Test_Flash_SourceInFlash(void)
{
    const uint8_t *src = (const uint8_t *)BOARD_FLASH_START_ADDR;
    const size_t dst = BOARD_FLASH_TEST_ADDR + PAGE_SZ - 3;
    const size_t len = 2 * PAGE_SZ + 10;

    EraseTestSector();
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, dst, src, len),
                   WHAL_SUCCESS);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)dst, src, len);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst - 1), 0xFF);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst + len), 0xFF);
}

/* Quad read, if the flash has QE set, must survive an erase and a write:
 * the RAM routine re-enters XIP through boot2 and then goes back to quad. */
static void Test_Flash_QuadXipAcrossWrite(void)
{
    const uint8_t pattern[8] = {1, 2, 3, 4, 0x55, 0xAA, 0x0F, 0xF0};
    whal_Error err;

    WHAL_ASSERT_EQ(whal_Rp2040_Flash_Ext_SetQuadXip(BOARD_FLASH_DEV, 3),
                   WHAL_EINVAL);
    err = whal_Rp2040_Flash_Ext_SetQuadXip(BOARD_FLASH_DEV, 4);
    if (err == WHAL_ENOTSUP)
        return;
    WHAL_ASSERT_EQ(err, WHAL_SUCCESS);

    EraseTestSector();
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    pattern, sizeof(pattern)), WHAL_SUCCESS);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)BOARD_FLASH_TEST_ADDR, pattern,
                       sizeof(pattern));
    /* Already in quad mode: a second call must be a no-op, not a hang. */
    WHAL_ASSERT_EQ(whal_Rp2040_Flash_Ext_SetQuadXip(BOARD_FLASH_DEV, 4),
                   WHAL_SUCCESS);
    EraseTestSector();
}

void whal_Test_Flash_Platform(void)
{
    WHAL_TEST(Test_Flash_OneByteKeepsPage);
    WHAL_TEST(Test_Flash_SourceInFlash);
    WHAL_TEST(Test_Flash_QuadXipAcrossWrite);
}
