/* test_xmc4_flash.c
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
#include <wolfHAL/flash/xmc4_flash.h>
#include "wolfHAL_board.h"
#include "test.h"

/* Linker symbols: the .data load image follows the code in flash */
extern uint8_t _sidata[];
extern uint8_t _sdata[];
extern uint8_t _edata[];

#define PAGE_SZ        WHAL_XMC4_FLASH_PAGE_SZ
/* S6 and S7, the last two 16 KB sectors, above the test image */
#define SMALL_SECTOR_SZ 0x4000
#define SMALL_S6        (BOARD_FLASH_START_ADDR + 6 * SMALL_SECTOR_SZ)
#define SMALL_S7        (BOARD_FLASH_START_ADDR + 7 * SMALL_SECTOR_SZ)

static uint8_t g_buf[3 * PAGE_SZ];

/* A short write programs its whole page; the rest reads as erased (0x00). */
static void Test_Flash_ShortWritePadsPage(void)
{
    const size_t page = BOARD_FLASH_TEST_ADDR + PAGE_SZ;
    const uint8_t val[3] = { 0xA5, 0x5A, 0xC3 };
    size_t i;

    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    BOARD_FLASH_SECTOR_SZ), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, page + 100, val,
                                    sizeof(val)), WHAL_SUCCESS);
    for (i = 0; i < PAGE_SZ; i++)
        g_buf[i] = 0;
    g_buf[100] = val[0];
    g_buf[101] = val[1];
    g_buf[102] = val[2];
    WHAL_ASSERT_MEM_EQ((const uint8_t *)page, g_buf, PAGE_SZ);
}

/* The source is in the flash being written: the driver stages it in RAM.
 * Unaligned at both ends, across four pages. */
static void Test_Flash_SourceInFlash(void)
{
    const uint8_t *src = (const uint8_t *)BOARD_FLASH_START_ADDR;
    const size_t dst = BOARD_FLASH_TEST_ADDR + PAGE_SZ - 3;
    const size_t len = 2 * PAGE_SZ + 10;

    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    BOARD_FLASH_SECTOR_SZ), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, dst, src, len),
                   WHAL_SUCCESS);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)dst, src, len);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst - 1), 0x00);
    WHAL_ASSERT_EQ(*(const volatile uint8_t *)(dst + len), 0x00);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, BOARD_FLASH_TEST_ADDR,
                                    BOARD_FLASH_SECTOR_SZ), WHAL_SUCCESS);
}

/* 16 KB sectors erase one at a time; a range that ends inside the 128 KB
 * sector S8 is refused before anything is erased. */
static void Test_Flash_SmallSectors(void)
{
    size_t i;

    if ((uintptr_t)_sidata + (uintptr_t)(_edata - _sdata) > SMALL_S6) {
        WHAL_SKIP();
    }
    for (i = 0; i < PAGE_SZ; i++)
        g_buf[i] = (uint8_t)(i ^ 0x3C);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, SMALL_S6,
                                    2 * SMALL_SECTOR_SZ), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, SMALL_S6, g_buf, PAGE_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Write(BOARD_FLASH_DEV, SMALL_S7, g_buf, PAGE_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, SMALL_S7,
                                    SMALL_SECTOR_SZ + PAGE_SZ), WHAL_EINVAL);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)SMALL_S7, g_buf, PAGE_SZ);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, SMALL_S7,
                                    SMALL_SECTOR_SZ), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(*(const volatile uint32_t *)SMALL_S7, 0);
    WHAL_ASSERT_MEM_EQ((const uint8_t *)SMALL_S6, g_buf, PAGE_SZ);
    WHAL_ASSERT_EQ(whal_Flash_Erase(BOARD_FLASH_DEV, SMALL_S6,
                                    SMALL_SECTOR_SZ), WHAL_SUCCESS);
}

void whal_Test_Flash_Platform(void)
{
    WHAL_TEST(Test_Flash_ShortWritePadsPage);
    WHAL_TEST(Test_Flash_SourceInFlash);
    WHAL_TEST(Test_Flash_SmallSectors);
}
