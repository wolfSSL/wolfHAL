/* xmc4_gpio.c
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
#include "wolfHAL_board.h"  /* provides WHAL_CFG_XMC4_GPIO_DEV initializer */
#include <wolfHAL/gpio/xmc4_gpio.h>
#include <wolfHAL/gpio/gpio.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

/* Port registers (XMC4700 RM 26.8) */
#define PORT_STRIDE          0x100
#define PORT_OUT_REG         0x00
#define PORT_OMR_REG         0x04
#define PORT_IOCR_REG(pin)   (0x10 + ((pin) >> 2) * 4)
#define PORT_IN_REG          0x24
#define PORT_PDR_REG(pin)    (0x40 + ((pin) >> 3) * 4)
#define PORT_PDISC_REG       0x60
#define PORT_HWSEL_REG       0x74

#define PORT_IOCR_PC_Pos(pin)  (3 + ((pin) & 3) * 8)
#define PORT_IOCR_PC_Msk(pin)  (WHAL_BITMASK(5) << PORT_IOCR_PC_Pos(pin))
#define PORT_PDR_Pos(pin)      (((pin) & 7) * 4)
#define PORT_PDR_Msk(pin)      (WHAL_BITMASK(3) << PORT_PDR_Pos(pin))
#define PORT_HWSEL_Msk(pin)    (WHAL_BITMASK(2) << ((pin) * 2))

#define PORT_PC_OUTPUT_Msk   0x10
#define PORT_MODE_PC_Msk     0x1F
#define PORT_MODE_HW_Pos     5
#define PORT_MODE_HW_Msk     (WHAL_BITMASK(2) << PORT_MODE_HW_Pos)
#define PORT_PIN_COUNT       16

#ifdef WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING
#define whal_Xmc4_Gpio_Init   whal_Gpio_Init
#define whal_Xmc4_Gpio_Deinit whal_Gpio_Deinit
#define whal_Xmc4_Gpio_Get    whal_Gpio_Get
#define whal_Xmc4_Gpio_Set    whal_Gpio_Set
#endif /* WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING */

const whal_Gpio whal_Xmc4_Gpio_Dev = WHAL_CFG_XMC4_GPIO_DEV;

static int whal_Xmc4_Gpio_IsAnalogPort(uint8_t port)
{
    return port == 14 || port == 15;
}

static whal_Error whal_Xmc4_Gpio_InitPin(uintptr_t base,
                                         const whal_Xmc4_Gpio_PinCfg *p)
{
    uintptr_t port;
    uint32_t pc;
    uint32_t hw;
    int output;

    pc = p->mode & PORT_MODE_PC_Msk;
    hw = (p->mode & PORT_MODE_HW_Msk) >> PORT_MODE_HW_Pos;
    if ((p->port > 9 && !whal_Xmc4_Gpio_IsAnalogPort(p->port)) ||
        p->pin >= PORT_PIN_COUNT || hw == 3 ||
        (p->mode & ~(PORT_MODE_PC_Msk | PORT_MODE_HW_Msk)) ||
        p->strength > 7) {
        return WHAL_EINVAL;
    }
    output = (pc & PORT_PC_OUTPUT_Msk) != 0 || hw != 0;
    if (output && whal_Xmc4_Gpio_IsAnalogPort(p->port))
        return WHAL_EINVAL;
    port = base + p->port * PORT_STRIDE;

    /* Input with software control first, so the pin never drives a stale
     * level while it is reconfigured. */
    whal_Reg32_Update(port, PORT_IOCR_REG(p->pin), PORT_IOCR_PC_Msk(p->pin), 0);
    whal_Reg32_Update(port, PORT_HWSEL_REG, PORT_HWSEL_Msk(p->pin), 0);
    if (whal_Xmc4_Gpio_IsAnalogPort(p->port))
        whal_Reg32_Update(port, PORT_PDISC_REG, 1UL << p->pin, 0);

    if (output) {
        /* Level first, so an output does not glitch when it turns on. */
        whal_Reg32_Write(port, PORT_OMR_REG,
                         p->init ? (1UL << p->pin) : (1UL << (p->pin + 16)));
        whal_Reg32_Update(port, PORT_PDR_REG(p->pin), PORT_PDR_Msk(p->pin),
                          (uint32_t)p->strength << PORT_PDR_Pos(p->pin));
    }
    whal_Reg32_Update(port, PORT_IOCR_REG(p->pin), PORT_IOCR_PC_Msk(p->pin),
                      pc << PORT_IOCR_PC_Pos(p->pin));
    if (hw != 0) {
        whal_Reg32_Update(port, PORT_HWSEL_REG, PORT_HWSEL_Msk(p->pin),
                          hw << (p->pin * 2));
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Gpio_Init(whal_Gpio *gpioDev)
{
    const whal_Xmc4_Gpio_Cfg *cfg =
        (const whal_Xmc4_Gpio_Cfg *)whal_Xmc4_Gpio_Dev.cfg;
    whal_Error err;

    (void)gpioDev;

    for (size_t i = 0; i < cfg->pinCount; i++) {
        err = whal_Xmc4_Gpio_InitPin(whal_Xmc4_Gpio_Dev.base,
                                     &cfg->pinCfg[i]);
        if (err)
            return err;
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Gpio_Deinit(whal_Gpio *gpioDev)
{
    const whal_Xmc4_Gpio_Cfg *cfg =
        (const whal_Xmc4_Gpio_Cfg *)whal_Xmc4_Gpio_Dev.cfg;
    const whal_Xmc4_Gpio_PinCfg *p;

    (void)gpioDev;

    for (size_t i = 0; i < cfg->pinCount; i++) {
        p = &cfg->pinCfg[i];
        if (p->pin >= PORT_PIN_COUNT ||
            (p->port > 9 && !whal_Xmc4_Gpio_IsAnalogPort(p->port)))
            continue;
        whal_Reg32_Update(whal_Xmc4_Gpio_Dev.base + p->port * PORT_STRIDE,
                          PORT_IOCR_REG(p->pin), PORT_IOCR_PC_Msk(p->pin), 0);
        whal_Reg32_Update(whal_Xmc4_Gpio_Dev.base + p->port * PORT_STRIDE,
                          PORT_HWSEL_REG, PORT_HWSEL_Msk(p->pin), 0);
    }
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Gpio_Get(whal_Gpio *gpioDev, size_t pin, size_t *value)
{
    const whal_Xmc4_Gpio_Cfg *cfg =
        (const whal_Xmc4_Gpio_Cfg *)whal_Xmc4_Gpio_Dev.cfg;
    const whal_Xmc4_Gpio_PinCfg *p;
    uintptr_t port;
    uint32_t reg;

    (void)gpioDev;

    if (!value || pin >= cfg->pinCount)
        return WHAL_EINVAL;

    p = &cfg->pinCfg[pin];
    port = whal_Xmc4_Gpio_Dev.base + p->port * PORT_STRIDE;
    if (p->mode == WHAL_XMC4_GPIO_MODE_OUTPUT ||
        p->mode == WHAL_XMC4_GPIO_MODE_OUTPUT_OD) {
        reg = whal_Reg32_Read(port, PORT_OUT_REG);
    }
    else {
        reg = whal_Reg32_Read(port, PORT_IN_REG);
    }
    *value = (reg >> p->pin) & 1UL;
    return WHAL_SUCCESS;
}

whal_Error whal_Xmc4_Gpio_Set(whal_Gpio *gpioDev, size_t pin, size_t value)
{
    const whal_Xmc4_Gpio_Cfg *cfg =
        (const whal_Xmc4_Gpio_Cfg *)whal_Xmc4_Gpio_Dev.cfg;
    const whal_Xmc4_Gpio_PinCfg *p;

    (void)gpioDev;

    if (pin >= cfg->pinCount)
        return WHAL_EINVAL;

    p = &cfg->pinCfg[pin];
    whal_Reg32_Write(whal_Xmc4_Gpio_Dev.base + p->port * PORT_STRIDE,
                     PORT_OMR_REG,
                     value ? (1UL << p->pin) : (1UL << (p->pin + 16)));
    return WHAL_SUCCESS;
}

#ifndef WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING
const whal_GpioDriver whal_Xmc4_Gpio_Driver = {
    .Init = whal_Xmc4_Gpio_Init,
    .Deinit = whal_Xmc4_Gpio_Deinit,
    .Get = whal_Xmc4_Gpio_Get,
    .Set = whal_Xmc4_Gpio_Set,
};
#endif /* !WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING */
