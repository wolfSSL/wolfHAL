/* psoc5lp_gpio.c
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
#include "wolfHAL_board.h" /* provides WHAL_CFG_PSOC5LP_GPIO_DEV initializer */
#include <wolfHAL/gpio/psoc5lp_gpio.h>
#include <wolfHAL/gpio/gpio.h>
#include <wolfHAL/error.h>

/* PRTx_PCy pin configuration register */
#define PC_DR_Msk      0x01
#define PC_DM_Pos      1
#define PC_DM_Msk      (0x07 << PC_DM_Pos)
#define PC_PS_Msk      0x10
#define PC_BYP_Msk     0x80

#define PORT_STRIDE    8
#define PORT_PIN_COUNT 8

#ifdef WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING
#define whal_Psoc5lp_Gpio_Init   whal_Gpio_Init
#define whal_Psoc5lp_Gpio_Deinit whal_Gpio_Deinit
#define whal_Psoc5lp_Gpio_Get    whal_Gpio_Get
#define whal_Psoc5lp_Gpio_Set    whal_Gpio_Set
#endif /* WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING */

const whal_Gpio whal_Psoc5lp_Gpio_Dev = WHAL_CFG_PSOC5LP_GPIO_DEV;

static int whal_Psoc5lp_Gpio_PortValid(uint8_t port)
{
    return port <= 6 || port == 12 || port == 15;
}

static volatile uint8_t *whal_Psoc5lp_Gpio_Pc(uintptr_t base, uint8_t port,
                                              uint8_t pin)
{
    return (volatile uint8_t *)(base + port * PORT_STRIDE + pin);
}

whal_Error whal_Psoc5lp_Gpio_Ext_ConfigPin(uintptr_t base,
                                           const whal_Psoc5lp_Gpio_PinCfg *p)
{
    if (p == NULL || !whal_Psoc5lp_Gpio_PortValid(p->port) ||
        p->pin >= PORT_PIN_COUNT || p->mode > WHAL_PSOC5LP_GPIO_DM_PULLUPDOWN)
        return WHAL_EINVAL;

    /* One write sets the data, drive mode and bypass together, so an output
     * never drives a stale level. */
    *whal_Psoc5lp_Gpio_Pc(base, p->port, p->pin) =
        (uint8_t)((p->init ? PC_DR_Msk : 0) | (p->mode << PC_DM_Pos) |
                  (p->bypass ? PC_BYP_Msk : 0));
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Gpio_Init(whal_Gpio *gpioDev)
{
    const whal_Psoc5lp_Gpio_Cfg *cfg =
        (const whal_Psoc5lp_Gpio_Cfg *)whal_Psoc5lp_Gpio_Dev.cfg;
    whal_Error err;
    size_t i;

    (void)gpioDev;

    for (i = 0; i < cfg->pinCount; i++) {
        err = whal_Psoc5lp_Gpio_Ext_ConfigPin(whal_Psoc5lp_Gpio_Dev.base,
                                              &cfg->pinCfg[i]);
        if (err)
            return err;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Gpio_Deinit(whal_Gpio *gpioDev)
{
    const whal_Psoc5lp_Gpio_Cfg *cfg =
        (const whal_Psoc5lp_Gpio_Cfg *)whal_Psoc5lp_Gpio_Dev.cfg;
    const whal_Psoc5lp_Gpio_PinCfg *p;
    size_t i;

    (void)gpioDev;

    for (i = 0; i < cfg->pinCount; i++) {
        p = &cfg->pinCfg[i];
        if (!whal_Psoc5lp_Gpio_PortValid(p->port) || p->pin >= PORT_PIN_COUNT)
            continue;
        *whal_Psoc5lp_Gpio_Pc(whal_Psoc5lp_Gpio_Dev.base, p->port, p->pin) = 0;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Gpio_Get(whal_Gpio *gpioDev, size_t pin,
                                 size_t *value)
{
    const whal_Psoc5lp_Gpio_Cfg *cfg =
        (const whal_Psoc5lp_Gpio_Cfg *)whal_Psoc5lp_Gpio_Dev.cfg;
    const whal_Psoc5lp_Gpio_PinCfg *p;

    (void)gpioDev;

    if (value == NULL || pin >= cfg->pinCount)
        return WHAL_EINVAL;

    p = &cfg->pinCfg[pin];
    *value = (*whal_Psoc5lp_Gpio_Pc(whal_Psoc5lp_Gpio_Dev.base, p->port,
                                    p->pin) & PC_PS_Msk) ? 1 : 0;
    return WHAL_SUCCESS;
}

whal_Error whal_Psoc5lp_Gpio_Set(whal_Gpio *gpioDev, size_t pin,
                                 size_t value)
{
    const whal_Psoc5lp_Gpio_Cfg *cfg =
        (const whal_Psoc5lp_Gpio_Cfg *)whal_Psoc5lp_Gpio_Dev.cfg;
    const whal_Psoc5lp_Gpio_PinCfg *p;
    volatile uint8_t *pc;

    (void)gpioDev;

    if (pin >= cfg->pinCount)
        return WHAL_EINVAL;

    p = &cfg->pinCfg[pin];
    pc = whal_Psoc5lp_Gpio_Pc(whal_Psoc5lp_Gpio_Dev.base, p->port, p->pin);
    if (value)
        *pc |= PC_DR_Msk;
    else
        *pc &= (uint8_t)~PC_DR_Msk;
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING
const whal_GpioDriver whal_Psoc5lp_Gpio_Driver = {
    .Init = whal_Psoc5lp_Gpio_Init,
    .Deinit = whal_Psoc5lp_Gpio_Deinit,
    .Get = whal_Psoc5lp_Gpio_Get,
    .Set = whal_Psoc5lp_Gpio_Set,
};
#endif /* !WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING */
