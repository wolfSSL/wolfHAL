/* pl022_spi.h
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

#ifndef WHAL_PL022_SPI_H
#define WHAL_PL022_SPI_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/spi/spi.h>
#include <wolfHAL/timeout.h>

/*
 * @file pl022_spi.h
 * @brief Arm PrimeCell PL022 synchronous serial port (SSP) driver.
 *
 * Master mode, Motorola SPI frame format, 4- to 16-bit words (words wider
 * than 8 bits take two buffer bytes, low byte first). Chip select is a
 * GPIO driven by the caller. Used on the RP2040 SPI0 and SPI1.
 */

/*
 * @brief SPI device configuration.
 */
typedef struct whal_Pl022_Spi_Cfg {
    uint32_t pclk;         /* SSPCLK frequency in Hz (clk_peri on RP2040) */
    whal_Timeout *timeout; /* Bounds a whole SendRecv; NULL waits forever */
} whal_Pl022_Spi_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_PL022_SPI_DEV initializer in wolfHAL_board.h.
 */
#ifdef WHAL_CFG_PL022_SPI_SINGLE_INSTANCE
extern const whal_Spi whal_Pl022_Spi_Dev;
#endif

#ifndef WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the PL022.
 */
extern const whal_SpiDriver whal_Pl022_Spi_Driver;

/*
 * @brief Disable the port and select master mode.
 *
 * @param spiDev SPI device instance.
 *
 * @retval WHAL_SUCCESS Initialized.
 * @retval WHAL_EINVAL  Null pointer.
 */
whal_Error whal_Pl022_Spi_Init(whal_Spi *spiDev);

/*
 * @brief Disable the port.
 *
 * @param spiDev SPI device instance.
 *
 * @retval WHAL_SUCCESS Disabled.
 * @retval WHAL_EINVAL  Null pointer.
 */
whal_Error whal_Pl022_Spi_Deinit(whal_Spi *spiDev);

/*
 * @brief Set mode, word size and the fastest bit rate not above freq,
 * then enable the port.
 *
 * Bit rate = pclk / (CPSDVSR * (1 + SCR)), CPSDVSR even 2-254, SCR 0-255.
 *
 * @param spiDev SPI device instance.
 * @param comCfg Session settings; dataLines must be 1.
 *
 * @retval WHAL_SUCCESS Session started.
 * @retval WHAL_EINVAL  Null pointer or unsupported setting.
 */
whal_Error whal_Pl022_Spi_StartCom(whal_Spi *spiDev, whal_Spi_ComCfg *comCfg);

/*
 * @brief Disable the port.
 *
 * @param spiDev SPI device instance.
 *
 * @retval WHAL_SUCCESS Session ended.
 * @retval WHAL_EINVAL  Null pointer.
 */
whal_Error whal_Pl022_Spi_EndCom(whal_Spi *spiDev);

/*
 * @brief Full-duplex transfer of max(txLen, rxLen) bytes, keeping the
 * 8-entry FIFOs full.
 *
 * @param spiDev SPI device instance.
 * @param tx     Bytes to send, or NULL to send 0xFF.
 * @param txLen  Number of bytes in tx.
 * @param rx     Buffer for received bytes, or NULL to discard them.
 * @param rxLen  Number of bytes to keep.
 *
 * @retval WHAL_SUCCESS  Transfer completed.
 * @retval WHAL_EINVAL   Null pointer with a nonzero length, or a length
 *                       that is not whole words.
 * @retval WHAL_ETIMEOUT The port did not finish in time.
 */
whal_Error whal_Pl022_Spi_SendRecv(whal_Spi *spiDev, const void *tx,
                                   size_t txLen, void *rx, size_t rxLen);
#endif /* !WHAL_CFG_PL022_SPI_DIRECT_API_MAPPING */

#endif /* WHAL_PL022_SPI_H */
