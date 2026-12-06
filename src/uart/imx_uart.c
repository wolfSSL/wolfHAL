/* imx_uart.c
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
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
#include "wolfHAL_board.h"  /* provides WHAL_CFG_IMX_UART_DEV initializer */
#endif
#include <wolfHAL/uart/imx_uart.h>
#include <wolfHAL/uart/uart.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>
#include <wolfHAL/timeout.h>

/* Register map: i.MX6SL RM ch. "UART", same layout on i.MX6/7/8M. */

/* URXD: received byte and its status. */
#define UART_URXD_REG 0x00
#define UART_URXD_DATA_Msk WHAL_BITMASK(8)

#define UART_URXD_ERR_Pos 14
#define UART_URXD_ERR_Msk (1UL << UART_URXD_ERR_Pos)

/* UTXD */
#define UART_UTXD_REG 0x40

/* UCR1 */
#define UART_UCR1_REG 0x80
#define UART_UCR1_UARTEN_Pos 0
#define UART_UCR1_UARTEN_Msk (1UL << UART_UCR1_UARTEN_Pos)

/* UCR2 */
#define UART_UCR2_REG 0x84
#define UART_UCR2_SRST_Pos 0 /* active low: write 0 to reset, reads 1 when done */
#define UART_UCR2_SRST_Msk (1UL << UART_UCR2_SRST_Pos)

#define UART_UCR2_RXEN_Pos 1
#define UART_UCR2_RXEN_Msk (1UL << UART_UCR2_RXEN_Pos)

#define UART_UCR2_TXEN_Pos 2
#define UART_UCR2_TXEN_Msk (1UL << UART_UCR2_TXEN_Pos)

#define UART_UCR2_IRTS_Pos 14
#define UART_UCR2_IRTS_Msk (1UL << UART_UCR2_IRTS_Pos)

#define UART_UCR2_FORMAT_Msk (WHAL_IMX_UART_FORMAT_WS | \
                              WHAL_IMX_UART_FORMAT_STPB | \
                              WHAL_IMX_UART_FORMAT_PROE | \
                              WHAL_IMX_UART_FORMAT_PREN)

/* UCR3: RXDMUXSEL must always be set; DSR, DCD and RI keep their reset
 * value; ADNIMP selects the original autobaud logic (autobaud itself stays
 * off: UCR1.ADBR is clear). */
#define UART_UCR3_REG 0x88
#define UART_UCR3_RXDMUXSEL_Msk (1UL << 2)
#define UART_UCR3_ADNIMP_Msk (1UL << 7)
#define UART_UCR3_RI_Msk (1UL << 8)
#define UART_UCR3_DCD_Msk (1UL << 9)
#define UART_UCR3_DSR_Msk (1UL << 10)
#define UART_UCR3_VAL (UART_UCR3_DSR_Msk | UART_UCR3_DCD_Msk | \
                       UART_UCR3_RI_Msk | UART_UCR3_ADNIMP_Msk | \
                       UART_UCR3_RXDMUXSEL_Msk)

/* UCR4: CTS trigger level 32, interrupts off. */
#define UART_UCR4_REG 0x8C
#define UART_UCR4_CTSTL_Pos 10
#define UART_UCR4_VAL (32UL << UART_UCR4_CTSTL_Pos)

/* UFCR: TX trigger 2, RX trigger 1 (reset values), DCE mode. */
#define UART_UFCR_REG 0x90
#define UART_UFCR_RXTL_Pos 0
#define UART_UFCR_RFDIV_Pos 7
#define UART_UFCR_RFDIV_Max 6 /* 7 is reserved */
#define UART_UFCR_TXTL_Pos 10
#define UART_UFCR_TL ((2UL << UART_UFCR_TXTL_Pos) | (1UL << UART_UFCR_RXTL_Pos))

/* USR1: error flags, write 1 to clear. */
#define UART_USR1_REG 0x94
#define UART_USR1_FRAMERR_Msk (1UL << 10)
#define UART_USR1_PARITYERR_Msk (1UL << 15)

/* USR2 */
#define UART_USR2_REG 0x98
#define UART_USR2_RDR_Pos 0
#define UART_USR2_RDR_Msk (1UL << UART_USR2_RDR_Pos)

#define UART_USR2_ORE_Msk (1UL << 1) /* write 1 to clear */
#define UART_USR2_BRCD_Msk (1UL << 2) /* write 1 to clear */

#define UART_USR2_TXDC_Pos 3
#define UART_USR2_TXDC_Msk (1UL << UART_USR2_TXDC_Pos)

/* UBIR / UBMR: 16-bit baud ratio. UBIR is written first; the UBMR write
 * loads both. */
#define UART_UBIR_REG 0xA4
#define UART_UBMR_REG 0xA8
#define UART_UBxR_Msk WHAL_BITMASK(16)

/* UTS */
#define UART_UTS_REG 0xB4
#define UART_UTS_SOFTRST_Pos 0
#define UART_UTS_SOFTRST_Msk (1UL << UART_UTS_SOFTRST_Pos)

#define UART_UTS_TXFULL_Pos 4
#define UART_UTS_TXFULL_Msk (1UL << UART_UTS_TXFULL_Pos)

#ifdef WHAL_CFG_IMX_UART_DIRECT_API_MAPPING
#define whal_Imx_Uart_Init      whal_Uart_Init
#define whal_Imx_Uart_Deinit    whal_Uart_Deinit
#define whal_Imx_Uart_Send      whal_Uart_Send
#define whal_Imx_Uart_Recv      whal_Uart_Recv
#define whal_Imx_Uart_SendAsync whal_Uart_SendAsync
#define whal_Imx_Uart_RecvAsync whal_Uart_RecvAsync
#endif /* WHAL_CFG_IMX_UART_DIRECT_API_MAPPING */

#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
const whal_Uart whal_Imx_Uart_Dev = WHAL_CFG_IMX_UART_DEV;
#endif

/* Let queued bytes go out, then turn the UART off and reset it. The reset
 * runs on the module clock: UCR2.SRST reads back 1 and UTS.SOFTRST clears
 * once it has completed. */
static whal_Error whal_Imx_Uart_Reset(uintptr_t base, whal_Timeout *timeout)
{
    whal_Error err;

    if ((whal_Reg32_Read(base, UART_UCR1_REG) & UART_UCR1_UARTEN_Msk) &&
        (whal_Reg32_Read(base, UART_UCR2_REG) & UART_UCR2_TXEN_Msk)) {
        err = whal_Reg32_ReadPoll(base, UART_USR2_REG, UART_USR2_TXDC_Msk,
                                  UART_USR2_TXDC_Msk, timeout);
        if (err) {
            return err;
        }
    }

    whal_Reg32_Write(base, UART_UCR1_REG, 0);
    whal_Reg32_Write(base, UART_UCR2_REG, 0);

    err = whal_Reg32_ReadPoll(base, UART_UCR2_REG, UART_UCR2_SRST_Msk,
                              UART_UCR2_SRST_Msk, timeout);
    if (err) {
        return err;
    }
    return whal_Reg32_ReadPoll(base, UART_UTS_REG, UART_UTS_SOFTRST_Msk, 0,
                               timeout);
}

whal_Error whal_Imx_Uart_Init(whal_Uart *uartDev)
{
    whal_Error err;
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    const whal_Imx_Uart_Cfg *cfg =
        (const whal_Imx_Uart_Cfg *)whal_Imx_Uart_Dev.cfg;
    uintptr_t base = whal_Imx_Uart_Dev.base;
    (void)uartDev;
#else
    whal_Imx_Uart_Cfg *cfg;
    uintptr_t base;

    if (!uartDev || !uartDev->cfg) {
        return WHAL_EINVAL;
    }

    base = uartDev->base;
    cfg = (whal_Imx_Uart_Cfg *)uartDev->cfg;
#endif

    /* UBIR and UBMR are 16 bits. The baud is at most ref_clk / 16
     * (16x oversampling), so UBIR must not exceed UBMR. */
    if (cfg->rfdiv > UART_UFCR_RFDIV_Max || cfg->ubmr > UART_UBxR_Msk ||
        cfg->ubir > cfg->ubmr) {
        return WHAL_EINVAL;
    }

    err = whal_Imx_Uart_Reset(base, cfg->timeout);
    if (err) {
        return err;
    }

    whal_Reg32_Write(base, UART_UCR4_REG, UART_UCR4_VAL);
    whal_Reg32_Write(base, UART_UFCR_REG,
                     (cfg->rfdiv << UART_UFCR_RFDIV_Pos) | UART_UFCR_TL);
    whal_Reg32_Write(base, UART_UBIR_REG, cfg->ubir);
    whal_Reg32_Write(base, UART_UBMR_REG, cfg->ubmr);
    whal_Reg32_Write(base, UART_UCR2_REG,
                     (cfg->format & UART_UCR2_FORMAT_Msk) |
                     UART_UCR2_IRTS_Msk | UART_UCR2_RXEN_Msk |
                     UART_UCR2_TXEN_Msk | UART_UCR2_SRST_Msk);
    /* UCR3 after the baud registers, so RXDMUXSEL stays set. */
    whal_Reg32_Write(base, UART_UCR3_REG, UART_UCR3_VAL);
    whal_Reg32_Write(base, UART_UCR1_REG, UART_UCR1_UARTEN_Msk);

    return WHAL_SUCCESS;
}

whal_Error whal_Imx_Uart_Deinit(whal_Uart *uartDev)
{
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    const whal_Imx_Uart_Cfg *cfg =
        (const whal_Imx_Uart_Cfg *)whal_Imx_Uart_Dev.cfg;
    uintptr_t base = whal_Imx_Uart_Dev.base;
    (void)uartDev;
#else
    whal_Imx_Uart_Cfg *cfg;
    uintptr_t base;

    if (!uartDev || !uartDev->cfg) {
        return WHAL_EINVAL;
    }

    base = uartDev->base;
    cfg = (whal_Imx_Uart_Cfg *)uartDev->cfg;
#endif

    return whal_Imx_Uart_Reset(base, cfg->timeout);
}

whal_Error whal_Imx_Uart_Send(whal_Uart *uartDev, const void *data, size_t dataSz)
{
    const uint8_t *buf = data;
    whal_Error err;
    size_t i;
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    const whal_Imx_Uart_Cfg *cfg =
        (const whal_Imx_Uart_Cfg *)whal_Imx_Uart_Dev.cfg;
    uintptr_t base = whal_Imx_Uart_Dev.base;
    (void)uartDev;

    if (!data) {
        return WHAL_EINVAL;
    }
#else
    uintptr_t base;
    whal_Imx_Uart_Cfg *cfg;

    if (!uartDev || !uartDev->cfg || !data) {
        return WHAL_EINVAL;
    }

    base = uartDev->base;
    cfg = (whal_Imx_Uart_Cfg *)uartDev->cfg;
#endif

    for (i = 0; i < dataSz; ++i) {
        /* Wait for room in the TX FIFO. */
        err = whal_Reg32_ReadPoll(base, UART_UTS_REG, UART_UTS_TXFULL_Msk, 0,
                                  cfg->timeout);
        if (err) {
            return err;
        }
        whal_Reg32_Write(base, UART_UTXD_REG, buf[i]);
    }

    /* Wait until the FIFO and the shift register are empty. */
    return whal_Reg32_ReadPoll(base, UART_USR2_REG, UART_USR2_TXDC_Msk,
                               UART_USR2_TXDC_Msk, cfg->timeout);
}

whal_Error whal_Imx_Uart_Recv(whal_Uart *uartDev, void *data, size_t dataSz)
{
    uint8_t *buf = data;
    uint32_t rxd;
    whal_Error err;
    size_t i;
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    const whal_Imx_Uart_Cfg *cfg =
        (const whal_Imx_Uart_Cfg *)whal_Imx_Uart_Dev.cfg;
    uintptr_t base = whal_Imx_Uart_Dev.base;
    (void)uartDev;

    if (!data) {
        return WHAL_EINVAL;
    }
#else
    uintptr_t base;
    whal_Imx_Uart_Cfg *cfg;

    if (!uartDev || !uartDev->cfg || !data) {
        return WHAL_EINVAL;
    }

    base = uartDev->base;
    cfg = (whal_Imx_Uart_Cfg *)uartDev->cfg;
#endif

    for (i = 0; i < dataSz; ++i) {
        /* Wait for a byte in the RX FIFO. */
        err = whal_Reg32_ReadPoll(base, UART_USR2_REG, UART_USR2_RDR_Msk,
                                  UART_USR2_RDR_Msk, cfg->timeout);
        if (err) {
            return err;
        }

        /* One read: it takes the byte and its status off the FIFO. */
        rxd = whal_Reg32_Read(base, UART_URXD_REG);
        if (rxd & UART_URXD_ERR_Msk) {
            whal_Reg32_Write(base, UART_USR1_REG,
                             UART_USR1_PARITYERR_Msk | UART_USR1_FRAMERR_Msk);
            whal_Reg32_Write(base, UART_USR2_REG,
                             UART_USR2_ORE_Msk | UART_USR2_BRCD_Msk);
            return WHAL_EHARDWARE;
        }

        buf[i] = (uint8_t)(rxd & UART_URXD_DATA_Msk);
    }

    return WHAL_SUCCESS;
}

whal_Error whal_Imx_Uart_SendAsync(whal_Uart *uartDev, const void *data, size_t dataSz)
{
    (void)dataSz;
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    (void)uartDev;
    if (!data) {
#else
    if (!uartDev || !data) {
#endif
        return WHAL_EINVAL;
    }
    return WHAL_ENOTSUP;
}

whal_Error whal_Imx_Uart_RecvAsync(whal_Uart *uartDev, void *data, size_t dataSz)
{
    (void)dataSz;
#ifdef WHAL_CFG_IMX_UART_SINGLE_INSTANCE
    (void)uartDev;
    if (!data) {
#else
    if (!uartDev || !data) {
#endif
        return WHAL_EINVAL;
    }
    return WHAL_ENOTSUP;
}

#ifndef WHAL_CFG_IMX_UART_DIRECT_API_MAPPING
const whal_UartDriver whal_Imx_Uart_Driver = {
    .Init = whal_Imx_Uart_Init,
    .Deinit = whal_Imx_Uart_Deinit,
    .Send = whal_Imx_Uart_Send,
    .Recv = whal_Imx_Uart_Recv,
    .SendAsync = whal_Imx_Uart_SendAsync,
    .RecvAsync = whal_Imx_Uart_RecvAsync,
};
#endif /* !WHAL_CFG_IMX_UART_DIRECT_API_MAPPING */
