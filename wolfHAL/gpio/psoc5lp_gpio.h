/* psoc5lp_gpio.h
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

#ifndef WHAL_PSOC5LP_GPIO_H
#define WHAL_PSOC5LP_GPIO_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/gpio/gpio.h>

/*
 * @file psoc5lp_gpio.h
 * @brief PSoC 5LP GPIO and SIO pin driver.
 *
 * Each pin is configured through its pin configuration register PRTx_PCy
 * (device base PRT0_PC0, then base + port * 8 + pin), which holds the
 * output data, the drive mode and the bypass bit. Ports 0-6, 12 (SIO) and
 * 15 exist. A pin in bypass mode is driven from the digital system
 * interconnect (a UDB) instead of the data register.
 */

/*
 * @brief Drive modes.
 */
#define WHAL_PSOC5LP_GPIO_DM_ANALOG     0 /* analog high-Z, reset default */
#define WHAL_PSOC5LP_GPIO_DM_INPUT      1 /* digital high-Z input */
#define WHAL_PSOC5LP_GPIO_DM_PULLUP     2 /* resistive pull-up, set init 1 */
#define WHAL_PSOC5LP_GPIO_DM_PULLDOWN   3 /* resistive pull-down */
#define WHAL_PSOC5LP_GPIO_DM_OD_LOW     4 /* open drain, drives low */
#define WHAL_PSOC5LP_GPIO_DM_OD_HIGH    5 /* open drain, drives high */
#define WHAL_PSOC5LP_GPIO_DM_STRONG     6 /* strong push-pull */
#define WHAL_PSOC5LP_GPIO_DM_PULLUPDOWN 7

/*
 * @brief One pin. init is the data register value: the level of an
 * output, or 1 to enable a pull-up. bypass hands the output to a UDB.
 */
typedef struct {
    uint8_t port;
    uint8_t pin;
    uint8_t mode;
    uint8_t init;
    uint8_t bypass;
} whal_Psoc5lp_Gpio_PinCfg;

/*
 * @brief Initializer for a whal_Psoc5lp_Gpio_PinCfg.
 */
#define WHAL_PSOC5LP_GPIO_PIN(port, pin, mode, init, bypass) \
    { (port), (pin), (mode), (init), (bypass) }

typedef struct {
    const whal_Psoc5lp_Gpio_PinCfg *pinCfg; /* Array of pin configurations */
    size_t pinCount;                        /* Number of pins to configure */
} whal_Psoc5lp_Gpio_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_PSOC5LP_GPIO_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Gpio whal_Psoc5lp_Gpio_Dev;

/*
 * @brief Configure one pin, outside the pin table. Used by boards that must
 * change a pin at a specific point, such as a UDB UART's TX pin.
 *
 * @param base Device base (PRT0_PC0).
 * @param p    Pin settings.
 *
 * @retval WHAL_SUCCESS Pin configured.
 * @retval WHAL_EINVAL  Null pin, or a port, pin or mode out of range.
 */
whal_Error whal_Psoc5lp_Gpio_Ext_ConfigPin(uintptr_t base,
                                           const whal_Psoc5lp_Gpio_PinCfg *p);

#ifndef WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING
/*
 * @brief Driver instance for PSoC 5LP GPIO.
 */
extern const whal_GpioDriver whal_Psoc5lp_Gpio_Driver;

/*
 * @brief Configure every pin in the table.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS All pins configured.
 * @retval WHAL_EINVAL  A port, pin or mode is out of range.
 */
whal_Error whal_Psoc5lp_Gpio_Init(whal_Gpio *gpioDev);
/*
 * @brief Return every pin in the table to analog high-Z.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Psoc5lp_Gpio_Deinit(whal_Gpio *gpioDev);
/*
 * @brief Read a pin's pad state.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   Output, 0 or 1.
 *
 * @retval WHAL_SUCCESS Value read.
 * @retval WHAL_EINVAL  Null value or index out of range.
 */
whal_Error whal_Psoc5lp_Gpio_Get(whal_Gpio *gpioDev, size_t pin,
                                 size_t *value);
/*
 * @brief Set a pin's data register.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   0 or nonzero.
 *
 * @retval WHAL_SUCCESS Level set.
 * @retval WHAL_EINVAL  Index out of range.
 */
whal_Error whal_Psoc5lp_Gpio_Set(whal_Gpio *gpioDev, size_t pin,
                                 size_t value);
#endif /* !WHAL_CFG_PSOC5LP_GPIO_DIRECT_API_MAPPING */

#endif /* WHAL_PSOC5LP_GPIO_H */
