/* xmc4_eth.h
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

#ifndef WHAL_XMC4_ETH_H
#define WHAL_XMC4_ETH_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/eth/eth.h>
#include <wolfHAL/timeout.h>

/*
 * @file xmc4_eth.h
 * @brief Infineon XMC4000 ETH0 MAC driver.
 *
 * ETH0 is a Synopsys DWC Ethernet MAC 3.x (MAC at 0x0000, DMA at 0x1000
 * from the base) with 10/100 Mbps over MII or RMII. The driver polls 4-word
 * descriptor rings (ring mode, no chaining, no enhanced descriptors) whose
 * memory the board provides. Init also writes ETH0_CON, which selects the
 * RMII/MII mode and the port pins each receive signal comes from.
 */

/* DMA descriptor (4 x 32-bit words, 16 bytes) */
typedef struct {
    volatile uint32_t des[4];
} whal_Xmc4_Eth_Desc;

/*
 * @brief ETH0_CON input selections (XMC4700 RM 15.8). Each field picks the
 * pin a receive signal comes from: value A=0, B=1, C=2, D=3 of the RM table.
 */
#define WHAL_XMC4_ETH_CON_RXD0(s)    ((uint32_t)(s) << 0)
#define WHAL_XMC4_ETH_CON_RXD1(s)    ((uint32_t)(s) << 2)
#define WHAL_XMC4_ETH_CON_CLK_RMII(s) ((uint32_t)(s) << 8)
#define WHAL_XMC4_ETH_CON_CRS_DV(s)  ((uint32_t)(s) << 10)
#define WHAL_XMC4_ETH_CON_RXER(s)    ((uint32_t)(s) << 14)
#define WHAL_XMC4_ETH_CON_MDIO(s)    ((uint32_t)(s) << 22)
#define WHAL_XMC4_ETH_CON_RMII       (1UL << 26)

/*
 * @brief XMC4 ETH0 configuration.
 */
typedef struct whal_Xmc4_Eth_Cfg {
    whal_Xmc4_Eth_Desc *txDescs; /* TX descriptor ring, 4-byte aligned */
    uint8_t *txBufs;             /* TX frame buffers */
    size_t txDescCount;          /* Number of TX descriptors */
    size_t txBufSize;            /* TX buffer bytes, max 8191 */
    whal_Xmc4_Eth_Desc *rxDescs; /* RX descriptor ring, 4-byte aligned */
    uint8_t *rxBufs;             /* RX frame buffers, 4-byte aligned */
    size_t rxDescCount;          /* Number of RX descriptors */
    size_t rxBufSize;            /* RX buffer bytes, 4n, max 8188 */
    uintptr_t conBase;           /* ETH0_CON register address */
    uint32_t con;                /* ETH0_CON value (WHAL_XMC4_ETH_CON_*) */
    /* MDC clock range select (GMII_ADDRESS.CR) for fETH = fSYS / 2. MDC
     * must stay <= 2.5 MHz (IEEE 802.3).
     *   0: 60-100 MHz (/42)   1: 100-150 MHz (/62)
     *   2: 20-35  MHz (/16)   3: 35-60   MHz (/26) */
    uint8_t mdioCr;
    whal_Timeout *timeout;
} whal_Xmc4_Eth_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU from the
 * WHAL_CFG_XMC4_ETH_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Eth whal_Xmc4_Eth_Dev;

#ifndef WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING
/*
 * @brief Driver instance for XMC4 ETH0.
 */
extern const whal_EthDriver whal_Xmc4_Eth_Driver;

/*
 * @brief Initialize ETH0.
 *
 * Writes ETH0_CON, resets the DMA, then sets up the MAC, the descriptor
 * rings and the MAC address. Does not start TX/RX. The ETH0 clock must be
 * running and the RMII reference clock present, or the DMA reset times
 * out.
 *
 * @param ethDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS  Initialization completed.
 * @retval WHAL_EINVAL   Missing descriptor or buffer memory, a zero count,
 *                       or a buffer size the DMA cannot represent.
 * @retval WHAL_ETIMEOUT DMA reset did not complete.
 */
whal_Error whal_Xmc4_Eth_Init(whal_Eth *ethDev);

/*
 * @brief Stop ETH0 and reset its DMA.
 *
 * @param ethDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Eth_Deinit(whal_Eth *ethDev);

/*
 * @brief Set speed and duplex, then start the MAC and the DMA.
 *
 * @param ethDev Ignored (single instance).
 * @param speed  WHAL_ETH_SPEED_10 or WHAL_ETH_SPEED_100.
 * @param duplex WHAL_ETH_DUPLEX_HALF or WHAL_ETH_DUPLEX_FULL.
 *
 * @retval WHAL_SUCCESS MAC started.
 * @retval WHAL_EINVAL  Unsupported speed or duplex value.
 */
whal_Error whal_Xmc4_Eth_Start(whal_Eth *ethDev, uint8_t speed,
                               uint8_t duplex);

/*
 * @brief Stop the MAC and the DMA.
 *
 * @param ethDev Ignored (single instance).
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Eth_Stop(whal_Eth *ethDev);

/*
 * @brief Queue one frame for transmission.
 *
 * @param ethDev Ignored (single instance).
 * @param frame  Frame data, without the FCS.
 * @param len    Frame length in bytes.
 *
 * @retval WHAL_SUCCESS   Frame queued.
 * @retval WHAL_EINVAL    NULL frame, zero length, or longer than txBufSize.
 * @retval WHAL_ENOTREADY No free TX descriptor.
 */
whal_Error whal_Xmc4_Eth_Send(whal_Eth *ethDev, const void *frame,
                              size_t len);

/*
 * @brief Take one received frame, if there is one.
 *
 * @param ethDev Ignored (single instance).
 * @param frame  Buffer for the frame.
 * @param len    On entry the buffer size; on exit the frame length,
 *               including the FCS.
 *
 * @retval WHAL_SUCCESS   Frame received.
 * @retval WHAL_EINVAL    NULL argument, or the buffer is too small (len
 *                        then holds the frame length).
 * @retval WHAL_ENOTREADY No frame available.
 * @retval WHAL_EHARDWARE An errored frame was dropped.
 */
whal_Error whal_Xmc4_Eth_Recv(whal_Eth *ethDev, void *frame, size_t *len);

/*
 * @brief Read a PHY register over MDIO.
 *
 * @param ethDev  Ignored (single instance).
 * @param phyAddr PHY address (0-31).
 * @param reg     Register (0-31).
 * @param val     Output for the 16-bit value.
 *
 * @retval WHAL_SUCCESS  Read completed.
 * @retval WHAL_EINVAL   NULL val, or an address out of range.
 * @retval WHAL_ETIMEOUT MDIO stayed busy.
 */
whal_Error whal_Xmc4_Eth_MdioRead(whal_Eth *ethDev, uint8_t phyAddr,
                                  uint8_t reg, uint16_t *val);

/*
 * @brief Write a PHY register over MDIO.
 *
 * @param ethDev  Ignored (single instance).
 * @param phyAddr PHY address (0-31).
 * @param reg     Register (0-31).
 * @param val     16-bit value.
 *
 * @retval WHAL_SUCCESS  Write completed.
 * @retval WHAL_EINVAL   An address out of range.
 * @retval WHAL_ETIMEOUT MDIO stayed busy.
 */
whal_Error whal_Xmc4_Eth_MdioWrite(whal_Eth *ethDev, uint8_t phyAddr,
                                   uint8_t reg, uint16_t val);
#endif /* !WHAL_CFG_XMC4_ETH_DIRECT_API_MAPPING */

/*
 * @brief Enable or disable MAC-internal loopback (TX fed straight to RX).
 *
 * @param ethDev Ignored (single instance).
 * @param enable 1 to enable, 0 to disable.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Xmc4_Eth_Ext_EnableLoopback(whal_Eth *ethDev, uint8_t enable);

#endif /* WHAL_XMC4_ETH_H */
