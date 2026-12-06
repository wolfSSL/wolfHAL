/* imx6q.h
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

#ifndef WHAL_IMX6Q_H
#define WHAL_IMX6Q_H

#include <wolfHAL/uart/imx_uart.h>

/*
 * @file imx6q.h
 * @brief NXP i.MX 6Dual/6Quad platform definitions.
 */

/* Cortex-A9 MPCore private memory region (SCU, GIC, timers). */
#define WHAL_IMX6Q_A9MPCORE_BASE 0x00A00000

/* UARTs, i.MX UART (i.MX6DQ RM memory map). */
#define WHAL_IMX6Q_UART1_BASE 0x02020000
#define WHAL_IMX6Q_UART2_BASE 0x021E8000
#define WHAL_IMX6Q_UART3_BASE 0x021EC000
#define WHAL_IMX6Q_UART4_BASE 0x021F0000
#define WHAL_IMX6Q_UART5_BASE 0x021F4000
#define WHAL_IMX6Q_UART_DRIVER &whal_Imx_Uart_Driver

#endif /* WHAL_IMX6Q_H */
