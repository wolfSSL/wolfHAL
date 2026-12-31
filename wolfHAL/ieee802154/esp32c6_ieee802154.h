/* esp32c6_ieee802154.h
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

#ifndef WHAL_ESP32C6_IEEE802154_H
#define WHAL_ESP32C6_IEEE802154_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wolfHAL/ieee802154/ieee802154.h>

/*
 * @file esp32c6_ieee802154.h
 * @brief ESP32-C6 IEEE 802.15.4 radio driver.
 *
 * The 802.15.4 MAC block sends and receives frames, generates ACKs, filters
 * frames and runs single-shot CCA and energy detection. CSMA-CA backoff and
 * retransmission run in this driver on the MAC's timers.
 *
 * ACKs are sent for frame versions 0 and 1 only. A version 2 (802.15.4-2015)
 * frame that requests an ACK is delivered without one being sent.
 *
 * Before Init the board must bring up the RF front end with
 * whal_Esp32c6_RfPhy_Enable and whal_Esp32c6_RfPhy_EnableBtBb. The driver
 * also calls Espressif's baseband library (libbtbb.a) directly.
 *
 * Events are reported from whal_Esp32c6_Ieee802154_IrqHandler, which the board
 * calls from the MAC interrupt (WHAL_ESP32C6_INTSRC_IEEE802154).
 */

/*
 * @brief Radio device configuration.
 */
typedef struct {
    const uint8_t *eui64; /* Factory EUI-64, most significant byte first */
} whal_Esp32c6_Ieee802154_Cfg;

/*
 * @brief Single-instance device struct. Defined in the driver TU
 * from the WHAL_CFG_ESP32C6_IEEE802154_DEV initializer in wolfHAL_board.h.
 */
extern const whal_Ieee802154 whal_Esp32c6_Ieee802154_Dev;

#ifndef WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING
/*
 * @brief Driver instance for the ESP32-C6 802.15.4 radio.
 */
extern const whal_Ieee802154Driver whal_Esp32c6_Ieee802154_Driver;

/*
 * @brief Initialize the MAC.
 *
 * Defaults: channel 11, 20 dBm, CCA by energy at -60 dBm, PAN ID and short
 * address 0xffff, receiver off, pending table disabled.
 *
 * @param radioDev Radio device instance.
 *
 * @retval WHAL_SUCCESS Radio initialized.
 */
whal_Error whal_Esp32c6_Ieee802154_Init(whal_Ieee802154 *radioDev);

/*
 * @brief Stop the MAC. Only Init may start it again.
 *
 * @param radioDev Radio device instance.
 *
 * @retval WHAL_SUCCESS Radio stopped.
 */
whal_Error whal_Esp32c6_Ieee802154_Deinit(whal_Ieee802154 *radioDev);

/*
 * @brief Report the hardware capabilities.
 *
 * @param radioDev Radio device instance.
 * @param caps     Output for WHAL_IEEE802154_CAP_* flags.
 *
 * @retval WHAL_SUCCESS Capabilities reported.
 * @retval WHAL_EINVAL  caps is NULL.
 */
whal_Error whal_Esp32c6_Ieee802154_GetCaps(whal_Ieee802154 *radioDev,
                                           uint32_t *caps);

/*
 * @brief Set a radio attribute.
 *
 * TX power and the CCA attributes apply from the next transmit or CCA. The
 * others restart the receiver, dropping a frame that is only partly received. A
 * frame that ends during the restart is delivered or, if it was due an ACK,
 * dropped without one. During an operation the change applies once it ends.
 *
 * TX power is rounded down to a level the radio has: -15 to 18 dBm in 3 dB
 * steps, or 20 dBm. Promiscuous mode turns off automatic ACKs.
 *
 * @param radioDev Radio device instance.
 * @param attr     Attribute to set.
 * @param val      New value.
 *
 * @retval WHAL_SUCCESS   Attribute set.
 * @retval WHAL_EINVAL    Read-only attribute, or val is NULL.
 * @retval WHAL_ENOTREADY Radio not initialized.
 * @retval WHAL_ENOTSUP   Unknown attribute, channel outside 11-26, TX power
 *                        outside -15 to 20 dBm, or CCA mode outside 1-4.
 */
whal_Error whal_Esp32c6_Ieee802154_SetAttr(whal_Ieee802154 *radioDev,
                                           whal_Ieee802154_Attr attr,
                                           const whal_Ieee802154_AttrVal *val);

/*
 * @brief Get a radio attribute. TX power reads back as the level in use.
 *
 * @param radioDev Radio device instance.
 * @param attr     Attribute to read.
 * @param val      Output for the value.
 *
 * @retval WHAL_SUCCESS Attribute read.
 * @retval WHAL_EINVAL  val is NULL.
 * @retval WHAL_ENOTSUP Unknown attribute, or EUI64 with no eui64 in the cfg.
 */
whal_Error whal_Esp32c6_Ieee802154_GetAttr(whal_Ieee802154 *radioDev,
                                           whal_Ieee802154_Attr attr,
                                           whal_Ieee802154_AttrVal *val);

/*
 * @brief Start transmitting a frame. The frame is copied, so the caller's
 * buffer may be reused once this returns.
 *
 * Frames arriving between this call and TxConfirm are not received. That
 * includes CSMA-CA backoff, even with RX_ON_WHEN_IDLE set.
 *
 * @param radioDev Radio device instance.
 * @param frame    MAC header and payload, no FCS.
 * @param len      Frame length, at most WHAL_IEEE802154_FRAME_MAX.
 * @param txCfg    CSMA-CA and retry settings for this frame.
 *
 * @retval WHAL_SUCCESS   Transmit started.
 * @retval WHAL_EINVAL    Invalid arguments or frame too long.
 * @retval WHAL_ENOTREADY Operation in progress, frame being received, or radio
 *                        not initialized.
 * @retval WHAL_ENOTSUP   txCfg values out of range.
 */
whal_Error whal_Esp32c6_Ieee802154_Transmit(whal_Ieee802154 *radioDev,
                                            const uint8_t *frame, size_t len,
                                            const whal_Ieee802154_TxCfg *txCfg);

/*
 * @brief Read the instantaneous received signal strength on the current
 * channel.
 *
 * Each call returns one sample, and samples of a quiet channel vary widely;
 * EnergyDetect is steadier. The level is updated only while the receiver is on.
 * With the receiver off, this returns the last sample taken.
 *
 * @param radioDev Radio device instance.
 * @param rssi     Output in dBm.
 *
 * @retval WHAL_SUCCESS   RSSI read.
 * @retval WHAL_EINVAL    rssi is NULL.
 * @retval WHAL_ENOTREADY Radio not initialized.
 */
whal_Error whal_Esp32c6_Ieee802154_GetRssi(whal_Ieee802154 *radioDev,
                                           int8_t *rssi);

/*
 * @brief Start one 8-symbol (128 us) clear channel assessment on the current
 * channel. CcaConfirm reports the result.
 *
 * @param radioDev Radio device instance.
 *
 * @retval WHAL_SUCCESS   Assessment started.
 * @retval WHAL_ENOTREADY Operation in progress, frame being received, or radio
 *                        not initialized.
 */
whal_Error whal_Esp32c6_Ieee802154_Cca(whal_Ieee802154 *radioDev);

/*
 * @brief Start energy detection on the current channel. The duration is split
 * into 8-symbol (128 us) averaged measurements, and EdConfirm reports the
 * highest of them.
 *
 * @param radioDev   Radio device instance.
 * @param durationUs Measurement duration, rounded down to 16 us symbols.
 *
 * @retval WHAL_SUCCESS   Detection started.
 * @retval WHAL_ENOTREADY Operation in progress, frame being received, or radio
 *                        not initialized.
 * @retval WHAL_ENOTSUP   Duration shorter than one symbol.
 */
whal_Error whal_Esp32c6_Ieee802154_EnergyDetect(whal_Ieee802154 *radioDev,
                                                uint32_t durationUs);

/*
 * @brief Enable or disable the frame pending table.
 *
 * @param radioDev Radio device instance.
 * @param enable   true to set Frame Pending only for listed sources.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableEnable(whal_Ieee802154 *radioDev,
                                                      bool enable);

/*
 * @brief Add a short address to the frame pending table.
 *
 * @param radioDev Radio device instance.
 * @param addr     Short address.
 *
 * @retval WHAL_SUCCESS   Address added or already present.
 * @retval WHAL_ENOTREADY Table full.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableAddShort(whal_Ieee802154 *radioDev,
                                                        uint16_t addr);

/*
 * @brief Add an extended address to the frame pending table.
 *
 * @param radioDev Radio device instance.
 * @param addr     WHAL_IEEE802154_EXT_ADDR_SZ bytes, over-the-air order.
 *
 * @retval WHAL_SUCCESS   Address added or already present.
 * @retval WHAL_EINVAL    addr is NULL.
 * @retval WHAL_ENOTREADY Table full.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableAddExtended(whal_Ieee802154 *radioDev,
                                                           const uint8_t *addr);

/*
 * @brief Remove a short address from the frame pending table.
 *
 * @param radioDev Radio device instance.
 * @param addr     Short address.
 *
 * @retval WHAL_SUCCESS Address removed or not present.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableRemoveShort(whal_Ieee802154 *radioDev,
                                                           uint16_t addr);

/*
 * @brief Remove an extended address from the frame pending table.
 *
 * @param radioDev Radio device instance.
 * @param addr     WHAL_IEEE802154_EXT_ADDR_SZ bytes, over-the-air order.
 *
 * @retval WHAL_SUCCESS Address removed or not present.
 * @retval WHAL_EINVAL  addr is NULL.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableRemoveExtended(whal_Ieee802154 *radioDev,
                                                              const uint8_t *addr);

/*
 * @brief Remove every entry from the frame pending table.
 *
 * @param radioDev Radio device instance.
 *
 * @retval WHAL_SUCCESS Always.
 */
whal_Error whal_Esp32c6_Ieee802154_PendingTableClear(whal_Ieee802154 *radioDev);
#endif /* !WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING */

/*
 * @brief Handle the MAC interrupt and report events through cb.
 *
 * Call from the board's ISR for WHAL_ESP32C6_INTSRC_IEEE802154. Callbacks run
 * in interrupt context.
 *
 * @param radioDev Radio device instance.
 * @param cb       Event callbacks; NULL or NULL members ignore those events.
 * @param ctx      Context passed to each callback.
 */
void whal_Esp32c6_Ieee802154_IrqHandler(whal_Ieee802154 *radioDev,
                                        const whal_Ieee802154_Callbacks *cb,
                                        void *ctx);

#endif /* WHAL_ESP32C6_IEEE802154_H */
