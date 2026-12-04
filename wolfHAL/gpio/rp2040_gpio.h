/* rp2040_gpio.h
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

#ifndef WHAL_RP2040_GPIO_H
#define WHAL_RP2040_GPIO_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/gpio/gpio.h>

/*
 * @file rp2040_gpio.h
 * @brief RP2040 user bank GPIO driver (GPIO0-29).
 *
 * Each configured pin gets a function (IO_BANK0 FUNCSEL) and pad settings
 * (PADS_BANK0). Pins with the SIO function are driven through the SIO
 * block, whose address is the device base. The board takes IO_BANK0 and
 * PADS_BANK0 out of reset before Init.
 */

/*
 * @brief Pin functions (IO_BANK0 GPIOn_CTRL.FUNCSEL, RP2040 datasheet 2.19.2).
 */
#define WHAL_RP2040_GPIO_FUNC_SPI  1
#define WHAL_RP2040_GPIO_FUNC_UART 2
#define WHAL_RP2040_GPIO_FUNC_I2C  3
#define WHAL_RP2040_GPIO_FUNC_PWM  4
#define WHAL_RP2040_GPIO_FUNC_SIO  5
#define WHAL_RP2040_GPIO_FUNC_NULL 31

/*
 * @brief Direction of an SIO pin.
 */
#define WHAL_RP2040_GPIO_DIR_IN  0
#define WHAL_RP2040_GPIO_DIR_OUT 1

/*
 * @brief Pad pull resistor.
 */
#define WHAL_RP2040_GPIO_PULL_NONE 0
#define WHAL_RP2040_GPIO_PULL_UP   1
#define WHAL_RP2040_GPIO_PULL_DOWN 2

#define WHAL_RP2040_GPIO_PIN_COUNT 30

/*
 * @brief One pin. dir and init apply only to WHAL_RP2040_GPIO_FUNC_SIO;
 * init is the level an output starts at.
 */
typedef struct {
    uint8_t pin;
    uint8_t func;
    uint8_t dir;
    uint8_t pull;
    uint8_t init;
} whal_Rp2040_Gpio_PinCfg;

/*
 * @brief Initializer for a whal_Rp2040_Gpio_PinCfg.
 */
#define WHAL_RP2040_GPIO_PIN(pin, func, dir, pull, init) \
    { (pin), (func), (dir), (pull), (init) }

typedef struct {
    const whal_Rp2040_Gpio_PinCfg *pinCfg; /* Array of pin configurations */
    size_t pinCount;                       /* Number of pins to configure */
} whal_Rp2040_Gpio_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_RP2040_GPIO_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Gpio whal_Rp2040_Gpio_Dev;

#ifndef WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING
/*
 * @brief Driver instance for RP2040 GPIO.
 */
extern const whal_GpioDriver whal_Rp2040_Gpio_Driver;

/*
 * @brief Configure every pin in the table.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS All pins configured.
 * @retval WHAL_EINVAL  A pin number or setting is out of range.
 */
whal_Error whal_Rp2040_Gpio_Init(whal_Gpio *gpioDev);

/*
 * @brief Return every pin in the table to the NULL function, input.
 *
 * @param gpioDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Gpio_Deinit(whal_Gpio *gpioDev);

/*
 * @brief Read a pin: the driven level for an SIO output, else the pad input.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   Output, 0 or 1.
 *
 * @retval WHAL_SUCCESS Value read.
 * @retval WHAL_EINVAL  Null value or index out of range.
 */
whal_Error whal_Rp2040_Gpio_Get(whal_Gpio *gpioDev, size_t pin, size_t *value);

/*
 * @brief Drive an SIO pin.
 *
 * @param gpioDev Ignored (single instance).
 * @param pin     Index into the pin table.
 * @param value   0 or nonzero.
 *
 * @retval WHAL_SUCCESS Level set.
 * @retval WHAL_EINVAL  Index out of range.
 */
whal_Error whal_Rp2040_Gpio_Set(whal_Gpio *gpioDev, size_t pin, size_t value);
#endif /* !WHAL_CFG_RP2040_GPIO_DIRECT_API_MAPPING */

#endif /* WHAL_RP2040_GPIO_H */
