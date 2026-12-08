/* rp2040_rng.h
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

#ifndef WHAL_RP2040_RNG_H
#define WHAL_RP2040_RNG_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/rng/rng.h>

/*
 * @file rp2040_rng.h
 * @brief RP2040 ring oscillator random bit (ROSC RANDOMBIT).
 *
 * The RP2040 has no true random number generator. This driver samples the
 * jitter of the ring oscillator one bit at a time and removes bias with a
 * von Neumann extractor. It is not a certified entropy source: use it to
 * seed a DRBG, not as one. The ring oscillator must be running, which it
 * is from reset unless the board stopped it.
 */

typedef struct whal_Rp2040_Rng_Cfg {
    uint32_t maxPairs; /* Bit pairs to try per output byte before giving up */
} whal_Rp2040_Rng_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_RP2040_RNG_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Rng whal_Rp2040_Rng_Dev;

#ifndef WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the RP2040 ROSC random bit.
 */
extern const whal_RngDriver whal_Rp2040_Rng_Driver;

/*
 * @brief Check that the ring oscillator is running.
 *
 * @retval WHAL_SUCCESS    Ready.
 * @retval WHAL_EINVAL     Bad configuration.
 * @retval WHAL_EHARDWARE  The ring oscillator is off.
 */
whal_Error whal_Rp2040_Rng_Init(whal_Rng *rngDev);

/*
 * @brief No operation.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Rp2040_Rng_Deinit(whal_Rng *rngDev);

/*
 * @brief Fill a buffer with debiased random bits.
 *
 * @retval WHAL_SUCCESS    Buffer filled.
 * @retval WHAL_EINVAL     Null buffer.
 * @retval WHAL_EHARDWARE  The bit stream stuck (maxPairs equal pairs).
 */
whal_Error whal_Rp2040_Rng_Generate(whal_Rng *rngDev, void *rngData,
                                    size_t rngDataSz);
#endif /* !WHAL_CFG_RP2040_RNG_DIRECT_API_MAPPING */

#endif /* WHAL_RP2040_RNG_H */
