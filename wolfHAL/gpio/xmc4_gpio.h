/* xmc4_gpio.h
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

#ifndef WHAL_XMC4_GPIO_H
#define WHAL_XMC4_GPIO_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/gpio/gpio.h>

/*
 * @file xmc4_gpio.h
 * @brief Infineon XMC4000 port (GPIO) driver.
 *
 * Each configured pin gets a port control code (Pn_IOCRx.PCy, XMC4700 RM
 * 26.8) and, for outputs, an initial level and a pad driver strength
 * (Pn_PDRx). The device base is PORT0; port n is at base + n * 0x100.
 * Ports 14 and 15 are input-only and also analog: the driver enables
 * their digital input path (Pn_PDISC).
 */

/*
 * @brief Port control codes (RM Table 26-5).
 */
#define WHAL_XMC4_GPIO_MODE_INPUT          0x00
#define WHAL_XMC4_GPIO_MODE_INPUT_PULLDOWN 0x01
#define WHAL_XMC4_GPIO_MODE_INPUT_PULLUP   0x02
#define WHAL_XMC4_GPIO_MODE_OUTPUT         0x10
#define WHAL_XMC4_GPIO_MODE_OUTPUT_OD      0x18
#define WHAL_XMC4_GPIO_MODE_ALT(n)         (0x10 + (n)) /* push-pull ALTn */
#define WHAL_XMC4_GPIO_MODE_ALT_OD(n)      (0x18 + (n)) /* open-drain ALTn */
/* Hand the pin to peripheral hardware control path 0 or 1 (Pn_HWSEL), as
 * the ETH MDIO pin needs; the peripheral then drives its direction. */
#define WHAL_XMC4_GPIO_MODE_HW0            0x20
#define WHAL_XMC4_GPIO_MODE_HW1            0x40

/*
 * @brief Pad driver strength for an output (RM Table 26-7).
 */
#define WHAL_XMC4_GPIO_STRENGTH_STRONG_SHARP  0
#define WHAL_XMC4_GPIO_STRENGTH_STRONG_MEDIUM 1
#define WHAL_XMC4_GPIO_STRENGTH_STRONG_SOFT   2
#define WHAL_XMC4_GPIO_STRENGTH_STRONG_SLOW   3
#define WHAL_XMC4_GPIO_STRENGTH_MEDIUM        4
#define WHAL_XMC4_GPIO_STRENGTH_WEAK          7

/*
 * @brief One pin. init is the level an output starts at; strength applies
 * to output modes only.
 */
typedef struct {
    uint8_t port;
    uint8_t pin;
    uint8_t mode;
    uint8_t init;
    uint8_t strength;
} whal_Xmc4_Gpio_PinCfg;

/*
 * @brief Initializer for a whal_Xmc4_Gpio_PinCfg.
 */
#define WHAL_XMC4_GPIO_PIN(port, pin, mode, init, strength) \
    { (port), (pin), (mode), (init), (strength) }

typedef struct {
    const whal_Xmc4_Gpio_PinCfg *pinCfg; /* Array of pin configurations */
    size_t pinCount;                     /* Number of pins to configure */
} whal_Xmc4_Gpio_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_XMC4_GPIO_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Gpio whal_Xmc4_Gpio_Dev;

#ifndef WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING
/*
 * @brief Driver instance for XMC4 GPIO.
 */
extern const whal_GpioDriver whal_Xmc4_Gpio_Driver;

/*
 * @brief Configure every pin in the table.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS All pins configured.
 * @retval WHAL_EINVAL  A port, pin or setting is out of range.
 */
whal_Error whal_Xmc4_Gpio_Init(whal_Gpio *gpioDev);
/*
 * @brief Return every pin in the table to a plain input.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Gpio_Deinit(whal_Gpio *gpioDev);
/*
 * @brief Read a pin: the driven level for a GPIO output, else the pad input.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   Output, 0 or 1.
 *
 * @retval WHAL_SUCCESS Value read.
 * @retval WHAL_EINVAL  Null value or index out of range.
 */
whal_Error whal_Xmc4_Gpio_Get(whal_Gpio *gpioDev, size_t pin, size_t *value);
/*
 * @brief Drive a GPIO output.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   0 or nonzero.
 *
 * @retval WHAL_SUCCESS Level set.
 * @retval WHAL_EINVAL  Index out of range.
 */
whal_Error whal_Xmc4_Gpio_Set(whal_Gpio *gpioDev, size_t pin, size_t value);
#endif /* !WHAL_CFG_XMC4_GPIO_DIRECT_API_MAPPING */

#endif /* WHAL_XMC4_GPIO_H */
