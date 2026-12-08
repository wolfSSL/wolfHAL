/* imx6sl.h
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

#ifndef WHAL_IMX6SL_H
#define WHAL_IMX6SL_H

#include <wolfHAL/uart/imx_uart.h>

/*
 * @file imx6sl.h
 * @brief NXP i.MX 6SoloLite platform definitions.
 */

/* UARTs, i.MX UART (i.MX6SL RM memory map). */
#define WHAL_IMX6SL_UART1_BASE 0x02020000
#define WHAL_IMX6SL_UART2_BASE 0x02024000
#define WHAL_IMX6SL_UART3_BASE 0x02034000
#define WHAL_IMX6SL_UART4_BASE 0x02038000
#define WHAL_IMX6SL_UART5_BASE 0x02018000
#define WHAL_IMX6SL_UART_DRIVER &whal_Imx_Uart_Driver

#endif /* WHAL_IMX6SL_H */
