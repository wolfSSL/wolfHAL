/* psoc5lp_uart.c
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
#include "wolfHAL_board.h"
#include <wolfHAL/uart/psoc5lp_uart.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/error.h>

#define TX_STS_COMPLETE    0x01
#define TX_STS_FIFO_EMPTY  0x02
#define TX_STS_FIFO_FULL   0x04
#define TX_STS_DONE_Msk    (TX_STS_COMPLETE | TX_STS_FIFO_EMPTY)
#define RX_STS_BREAK       0x02
#define RX_STS_PAR_ERR     0x04
#define RX_STS_STOP_ERR    0x08
#define RX_STS_OVERRUN     0x10
#define RX_STS_NOT_EMPTY   0x20
#define RX_STS_ERR_Msk     (RX_STS_BREAK | RX_STS_PAR_ERR | \
                            RX_STS_STOP_ERR | RX_STS_OVERRUN)

#define RX_FIFO_DEPTH      4

#define REG8(a) (*(volatile uint8_t *)(uintptr_t)(a))

#ifdef WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING
#define whal_Psoc5lp_Uart_Init      whal_Uart_Init
#define whal_Psoc5lp_Uart_Deinit    whal_Uart_Deinit
#define whal_Psoc5lp_Uart_Send      whal_Uart_Send
#define whal_Psoc5lp_Uart_Recv      whal_Uart_Recv
#define whal_Psoc5lp_Uart_SendAsync whal_Uart_SendAsync
#define whal_Psoc5lp_Uart_RecvAsync whal_Uart_RecvAsync
#endif /* WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING */

whal_Error whal_Psoc5lp_Uart_Init(whal_Uart *uartDev)
{
    const whal_Psoc5lp_Uart_Cfg *cfg;
    size_t i;

    if (!uartDev || !uartDev->cfg)
        return WHAL_EINVAL;
    cfg = (const whal_Psoc5lp_Uart_Cfg *)uartDev->cfg;
    if ((cfg->startCount && !cfg->start) || (cfg->stopCount && !cfg->stop))
        return WHAL_EINVAL;

    whal_Psoc5lp_Udb_Write(cfg->start, cfg->startCount);

    /* Drop bytes and errors left from an earlier run */
    for (i = 0; i < RX_FIFO_DEPTH; i++) {
        if (REG8(cfg->regs.rxStatus) & RX_STS_NOT_EMPTY)
            (void)REG8(cfg->regs.rxFifo);
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Uart_Deinit(whal_Uart *uartDev)
{
    const whal_Psoc5lp_Uart_Cfg *cfg;

    if (!uartDev || !uartDev->cfg)
        return WHAL_EINVAL;
    cfg = (const whal_Psoc5lp_Uart_Cfg *)uartDev->cfg;
    if (cfg->stopCount && !cfg->stop)
        return WHAL_EINVAL;

    whal_Psoc5lp_Udb_Write(cfg->stop, cfg->stopCount);
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Uart_Send(whal_Uart *uartDev, const void *data,
                                  size_t dataSz)
{
    const whal_Psoc5lp_Uart_Cfg *cfg;
    const uint8_t *buf = data;
    size_t i;

    if (!uartDev || !uartDev->cfg || !data)
        return WHAL_EINVAL;
    cfg = (const whal_Psoc5lp_Uart_Cfg *)uartDev->cfg;
    if (dataSz == 0)
        return WHAL_SUCCESS;

    for (i = 0; i < dataSz; i++) {
        WHAL_TIMEOUT_START(cfg->timeout);
        while (REG8(cfg->regs.txStatus) & TX_STS_FIFO_FULL) {
            if (WHAL_TIMEOUT_EXPIRED(cfg->timeout))
                return WHAL_ETIMEOUT;
        }
        REG8(cfg->regs.txFifo) = buf[i];

        /* Complete latches when a byte's stop bit ends and clears on read.
         * It does not say which byte, so wait for each one. */
        WHAL_TIMEOUT_START(cfg->timeout);
        while ((REG8(cfg->regs.txStatus) & TX_STS_DONE_Msk) !=
               TX_STS_DONE_Msk) {
            if (WHAL_TIMEOUT_EXPIRED(cfg->timeout))
                return WHAL_ETIMEOUT;
        }
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Uart_Recv(whal_Uart *uartDev, void *data,
                                  size_t dataSz)
{
    const whal_Psoc5lp_Uart_Cfg *cfg;
    uint8_t *buf = data;
    uint8_t sts;
    uint8_t err;
    size_t i;

    if (!uartDev || !uartDev->cfg || !data)
        return WHAL_EINVAL;
    cfg = (const whal_Psoc5lp_Uart_Cfg *)uartDev->cfg;

    for (i = 0; i < dataSz; i++) {
        WHAL_TIMEOUT_START(cfg->timeout);
        /* The error bits clear on read, so collect them from every read */
        err = 0;
        do {
            sts = REG8(cfg->regs.rxStatus);
            err |= sts & RX_STS_ERR_Msk;
            if (!(sts & RX_STS_NOT_EMPTY) &&
                WHAL_TIMEOUT_EXPIRED(cfg->timeout))
                return err ? WHAL_EHARDWARE : WHAL_ETIMEOUT;
        } while (!(sts & RX_STS_NOT_EMPTY));
        buf[i] = REG8(cfg->regs.rxFifo);
        if (err)
            return WHAL_EHARDWARE;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Uart_SendAsync(whal_Uart *uartDev, const void *data,
                                       size_t dataSz)
{
    (void)uartDev;
    (void)data;
    (void)dataSz;
    return WHAL_ENOTSUP;
}

whal_Error whal_Psoc5lp_Uart_RecvAsync(whal_Uart *uartDev, void *data,
                                       size_t dataSz)
{
    (void)uartDev;
    (void)data;
    (void)dataSz;
    return WHAL_ENOTSUP;
}

#ifndef WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING
const whal_UartDriver whal_Psoc5lp_Uart_Driver = {
    .Init = whal_Psoc5lp_Uart_Init,
    .Deinit = whal_Psoc5lp_Uart_Deinit,
    .Send = whal_Psoc5lp_Uart_Send,
    .Recv = whal_Psoc5lp_Uart_Recv,
    .SendAsync = whal_Psoc5lp_Uart_SendAsync,
    .RecvAsync = whal_Psoc5lp_Uart_RecvAsync,
};
#endif /* !WHAL_CFG_PSOC5LP_UART_DIRECT_API_MAPPING */
