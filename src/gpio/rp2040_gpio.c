/* rp2040_gpio.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_RP2040_GPIO_DEV initializer */
#include <wolfHAL/gpio/rp2040_gpio.h>
#include <wolfHAL/gpio/gpio.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

/* IO_BANK0: GPIOn_CTRL at 0x04 + 8n (RP2040 datasheet 2.19.6.1). */
#define IO_BANK0_BASE           0x40014000
#define IO_BANK0_CTRL_REG(n)    (0x04 + (n) * 8)
#define IO_BANK0_FUNCSEL_Msk    WHAL_BITMASK(5)

/* PADS_BANK0: GPIOn at 0x04 + 4n (datasheet 2.19.6.3). */
#define PADS_BANK0_BASE         0x4001C000
#define PADS_BANK0_REG(n)       (0x04 + (n) * 4)
#define PADS_PDE_Msk            (1UL << 2)
#define PADS_PUE_Msk            (1UL << 3)
#define PADS_IE_Msk             (1UL << 6)
#define PADS_OD_Msk             (1UL << 7)

/* SIO (datasheet 2.3.1.7) */
#define SIO_GPIO_IN_REG         0x004
#define SIO_GPIO_OUT_REG        0x010
#define SIO_GPIO_OUT_SET_REG    0x014
#define SIO_GPIO_OUT_CLR_REG    0x018
#define SIO_GPIO_OE_REG         0x020
#define SIO_GPIO_OE_SET_REG     0x024
#define SIO_GPIO_OE_CLR_REG     0x028

#ifdef WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING
#define whal_Rp2040_Gpio_Init   whal_Gpio_Init
#define whal_Rp2040_Gpio_Deinit whal_Gpio_Deinit
#define whal_Rp2040_Gpio_Get    whal_Gpio_Get
#define whal_Rp2040_Gpio_Set    whal_Gpio_Set
#endif /* WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING */

const whal_Gpio whal_Rp2040_Gpio_Dev = WHAL_CFG_RP2040_GPIO_DEV;

static whal_Error whal_Rp2040_Gpio_InitPin(uintptr_t sio,
                                           const whal_Rp2040_Gpio_PinCfg *p)
{
    uint32_t mask;
    uint32_t pad = PADS_IE_Msk;

    if (p->pin >= WHAL_RP2040_GPIO_PIN_COUNT ||
        p->func > WHAL_RP2040_GPIO_FUNC_NULL ||
        p->pull > WHAL_RP2040_GPIO_PULL_DOWN) {
        return WHAL_EINVAL;
    }
    mask = 1UL << p->pin;

    if (p->pull == WHAL_RP2040_GPIO_PULL_UP)
        pad |= PADS_PUE_Msk;
    else if (p->pull == WHAL_RP2040_GPIO_PULL_DOWN)
        pad |= PADS_PDE_Msk;
    /* Input enabled, output driver not disabled (OD = 0). */
    whal_Reg32_Update(PADS_BANK0_BASE, PADS_BANK0_REG(p->pin),
                      PADS_OD_Msk | PADS_IE_Msk | PADS_PUE_Msk | PADS_PDE_Msk,
                      pad);

    if (p->func == WHAL_RP2040_GPIO_FUNC_SIO) {
        /* Level first, so an output does not glitch when it turns on. */
        whal_Reg32_Write(sio, p->init ? SIO_GPIO_OUT_SET_REG :
                         SIO_GPIO_OUT_CLR_REG, mask);
        whal_Reg32_Write(sio, (p->dir == WHAL_RP2040_GPIO_DIR_OUT) ?
                         SIO_GPIO_OE_SET_REG : SIO_GPIO_OE_CLR_REG, mask);
    }
    whal_Reg32_Write(IO_BANK0_BASE, IO_BANK0_CTRL_REG(p->pin),
                     p->func & IO_BANK0_FUNCSEL_Msk);
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Gpio_Init(whal_Gpio *gpioDev)
{
    const whal_Rp2040_Gpio_Cfg *cfg =
        (const whal_Rp2040_Gpio_Cfg *)whal_Rp2040_Gpio_Dev.cfg;
    whal_Error err;

    (void)gpioDev;

    for (size_t i = 0; i < cfg->pinCount; i++) {
        err = whal_Rp2040_Gpio_InitPin(whal_Rp2040_Gpio_Dev.base,
                                       &cfg->pinCfg[i]);
        if (err)
            return err;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Gpio_Deinit(whal_Gpio *gpioDev)
{
    const whal_Rp2040_Gpio_Cfg *cfg =
        (const whal_Rp2040_Gpio_Cfg *)whal_Rp2040_Gpio_Dev.cfg;
    const whal_Rp2040_Gpio_PinCfg *p;

    (void)gpioDev;

    for (size_t i = 0; i < cfg->pinCount; i++) {
        p = &cfg->pinCfg[i];
        if (p->pin >= WHAL_RP2040_GPIO_PIN_COUNT)
            continue;
        whal_Reg32_Write(whal_Rp2040_Gpio_Dev.base, SIO_GPIO_OE_CLR_REG,
                         1UL << p->pin);
        whal_Reg32_Write(IO_BANK0_BASE, IO_BANK0_CTRL_REG(p->pin),
                         WHAL_RP2040_GPIO_FUNC_NULL);
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Gpio_Get(whal_Gpio *gpioDev, size_t pin, size_t *value)
{
    const whal_Rp2040_Gpio_Cfg *cfg =
        (const whal_Rp2040_Gpio_Cfg *)whal_Rp2040_Gpio_Dev.cfg;
    const whal_Rp2040_Gpio_PinCfg *p;
    uint32_t reg;

    (void)gpioDev;

    if (!value || pin >= cfg->pinCount)
        return WHAL_EINVAL;

    p = &cfg->pinCfg[pin];
    if (p->func == WHAL_RP2040_GPIO_FUNC_SIO &&
        p->dir == WHAL_RP2040_GPIO_DIR_OUT) {
        reg = whal_Reg32_Read(whal_Rp2040_Gpio_Dev.base, SIO_GPIO_OUT_REG);
    }
    else {
        reg = whal_Reg32_Read(whal_Rp2040_Gpio_Dev.base, SIO_GPIO_IN_REG);
    }
    *value = (reg >> p->pin) & 1UL;
    return WHAL_SUCCESS;
}

whal_Error whal_Rp2040_Gpio_Set(whal_Gpio *gpioDev, size_t pin, size_t value)
{
    const whal_Rp2040_Gpio_Cfg *cfg =
        (const whal_Rp2040_Gpio_Cfg *)whal_Rp2040_Gpio_Dev.cfg;

    (void)gpioDev;

    if (pin >= cfg->pinCount)
        return WHAL_EINVAL;

    whal_Reg32_Write(whal_Rp2040_Gpio_Dev.base,
                     value ? SIO_GPIO_OUT_SET_REG : SIO_GPIO_OUT_CLR_REG,
                     1UL << cfg->pinCfg[pin].pin);
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING
const whal_GpioDriver whal_Rp2040_Gpio_Driver = {
    .Init = whal_Rp2040_Gpio_Init,
    .Deinit = whal_Rp2040_Gpio_Deinit,
    .Get = whal_Rp2040_Gpio_Get,
    .Set = whal_Rp2040_Gpio_Set,
};
#endif /* !WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING */
