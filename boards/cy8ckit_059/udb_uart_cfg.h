/* udb_uart_cfg.h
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

#ifndef UDB_UART_CFG_H
#define UDB_UART_CFG_H

#include <wolfHAL/misc/psoc5lp_udb.h>

/* UDB placement of the UART in udb_uart_cfg.c */
#define UDB_TX_STS_MSK      0x4000658B
#define UDB_TX_STS          0x4000656B
#define UDB_TX_STS_ACTL     0x4000659B
#define UDB_TX_FIFO         0x4000654A
#define UDB_TX_CLK_D0       0x4000652B
#define UDB_TX_CLK_D1       0x4000653B
#define UDB_RX_CNT_PERIOD   0x40006589
#define UDB_RX_CNT_ACTL     0x40006599
#define UDB_RX_FIFO         0x40006549
#define UDB_RX_STS_MSK      0x40006588
#define UDB_RX_STS          0x40006568
#define UDB_RX_STS_ACTL     0x40006598

/* The UART needs its clock, digital divider 1, at 8x the baud rate */
#define UDB_UART_CLK_DIV     1
#define UDB_UART_START_COUNT 8
#define UDB_UART_STOP_COUNT  3

extern const whal_Psoc5lp_UdbCfg g_udbUartCfg;
extern const whal_Psoc5lp_UdbWrite g_udbUartStart[UDB_UART_START_COUNT];
extern const whal_Psoc5lp_UdbWrite g_udbUartStop[UDB_UART_STOP_COUNT];

#endif /* UDB_UART_CFG_H */
