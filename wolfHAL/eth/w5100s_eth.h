/* w5100s_eth.h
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

#ifndef WHAL_W5100S_ETH_H
#define WHAL_W5100S_ETH_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/eth/eth.h>
#include <wolfHAL/spi/spi.h>
#include <wolfHAL/gpio/gpio.h>
#include <wolfHAL/timeout.h>

/*
 * @file w5100s_eth.h
 * @brief WIZnet W5100S Ethernet controller over SPI, in MACRAW mode.
 *
 * The W5100S has a hardwired TCP/IP stack, a 10/100 MAC and PHY. This
 * driver uses only socket 0 in MACRAW mode, with the whole 8 KB RX and
 * 8 KB TX buffers, so the chip becomes a plain Ethernet MAC and the host
 * runs its own stack. Frames go in and out without the FCS.
 *
 * The board drives RSTn (a low pulse, then about 70 ms before the chip
 * answers) before Init. Init issues a software reset as well.
 *
 * The PHY is internal and is not reached over MDIO: MdioRead and MdioWrite
 * return WHAL_ENOTSUP. Link state comes from the PHYSR register through
 * whal_W5100s_Eth_Ext_GetPhyStatus(), which the w5100s_eth_phy driver uses.
 */

/*
 * @brief PHYSR bits.
 */
#define WHAL_W5100S_ETH_PHYSR_LINK   (1U << 0) /* 1: link up */
#define WHAL_W5100S_ETH_PHYSR_SPD10  (1U << 1) /* 1: 10 Mbit/s */
#define WHAL_W5100S_ETH_PHYSR_HALF   (1U << 2) /* 1: half duplex */

/*
 * @brief Largest frame without FCS.
 */
#define WHAL_W5100S_ETH_FRAME_MAX    1514

typedef struct whal_W5100s_Eth_Cfg {
    whal_Spi *spiDev;           /* SPI bus device */
    whal_Spi_ComCfg *spiComCfg; /* SPI session: mode 0 or 3, 8-bit */
    whal_Gpio *gpioDev;         /* GPIO device for chip select */
    size_t csPin;               /* GPIO pin index for chip select */
    whal_Timeout *timeout;      /* Bounds reset and socket commands */
    uint8_t macFilter;          /* 1: chip drops frames not for its MAC */
} whal_W5100s_Eth_Cfg;

/*
 * @brief Frame counters.
 */
typedef struct whal_W5100s_Eth_Stats {
    uint32_t rxFrames;
    uint32_t rxResync; /* RX ring lost framing and the socket was reopened */
    uint32_t txFrames;
    uint32_t txBusy;   /* Send found the previous frame still going out */
} whal_W5100s_Eth_Stats;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_W5100S_ETH_DEV initializer in wolfHAL_board.h; macAddr is the
 * address the chip is given.
 */
extern const whal_Eth whal_W5100s_Eth_Dev;

#ifndef WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the W5100S.
 */
extern const whal_EthDriver whal_W5100s_Eth_Driver;

/*
 * @brief Reset the chip, check its version, set the MAC address and open
 * socket 0 in MACRAW mode.
 *
 * @retval WHAL_SUCCESS    Ready to send and receive.
 * @retval WHAL_EINVAL     Bad configuration.
 * @retval WHAL_EHARDWARE  Wrong version, MAC read-back mismatch, or the
 *                         socket did not open.
 * @retval WHAL_ETIMEOUT   The software reset did not complete.
 */
whal_Error whal_W5100s_Eth_Init(whal_Eth *ethDev);

/*
 * @brief Close socket 0.
 *
 * @retval WHAL_SUCCESS Closed.
 */
whal_Error whal_W5100s_Eth_Deinit(whal_Eth *ethDev);

/*
 * @brief No operation: the internal PHY negotiates on its own.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_W5100s_Eth_Start(whal_Eth *ethDev, uint8_t speed,
                                 uint8_t duplex);

/*
 * @brief No operation; Deinit closes the socket.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_W5100s_Eth_Stop(whal_Eth *ethDev);

/*
 * @brief Copy a frame into the TX buffer and send it. Frames shorter than
 * 60 bytes are padded with zeros.
 *
 * @retval WHAL_SUCCESS   Frame handed to the chip.
 * @retval WHAL_EINVAL    Null frame, or length 0 or above 1514.
 * @retval WHAL_ENOTREADY The previous frame is still going out.
 * @retval WHAL_ETIMEOUT  The chip did not take the SEND command.
 */
whal_Error whal_W5100s_Eth_Send(whal_Eth *ethDev, const void *frame,
                                size_t len);

/*
 * @brief Take the next frame from the RX buffer.
 *
 * @retval WHAL_SUCCESS    Frame copied, *len set to its length.
 * @retval WHAL_EINVAL     Null pointer, or buffer too small (*len set to
 *                         the frame length, frame kept).
 * @retval WHAL_ENOTREADY  No frame waiting.
 * @retval WHAL_EHARDWARE  The RX buffer lost framing; the socket was
 *                         reopened and the frames in it dropped.
 */
whal_Error whal_W5100s_Eth_Recv(whal_Eth *ethDev, void *frame, size_t *len);

/*
 * @brief Not supported: the PHY is internal.
 *
 * @retval WHAL_EINVAL  Null val.
 * @retval WHAL_ENOTSUP Otherwise.
 */
whal_Error whal_W5100s_Eth_MdioRead(whal_Eth *ethDev, uint8_t phyAddr,
                                    uint8_t reg, uint16_t *val);

/*
 * @brief Not supported: the PHY is internal.
 *
 * @retval WHAL_ENOTSUP Always.
 */
whal_Error whal_W5100s_Eth_MdioWrite(whal_Eth *ethDev, uint8_t phyAddr,
                                     uint8_t reg, uint16_t val);
#endif /* !WHAL_CFG_W5100S_ETH_DIRECT_API_MAPPING */

/*
 * @brief Read the PHYSR register (WHAL_W5100S_ETH_PHYSR_* bits).
 *
 * @param ethDev Ignored (single instance).
 * @param physr  Output.
 *
 * @retval WHAL_SUCCESS Read.
 * @retval WHAL_EINVAL  Null physr.
 */
whal_Error whal_W5100s_Eth_Ext_GetPhyStatus(whal_Eth *ethDev, uint8_t *physr);

/*
 * @brief Copy the frame counters.
 *
 * @retval WHAL_SUCCESS Copied.
 * @retval WHAL_EINVAL  Null stats.
 */
whal_Error whal_W5100s_Eth_Ext_GetStats(whal_Eth *ethDev,
                                        whal_W5100s_Eth_Stats *stats);

#endif /* WHAL_W5100S_ETH_H */
