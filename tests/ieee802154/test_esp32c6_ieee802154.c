/* test_esp32c6_ieee802154.c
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
#include <stdbool.h>
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>
#include <wolfHAL/clock/esp32c6_clock.h>
#include <wolfHAL/ieee802154/ieee802154.h>
#include <wolfHAL/ieee802154/esp32c6_ieee802154.h>
#include <wolfHAL/platform/esp/esp32c6.h>
#include <wolfHAL/rf_phy/esp32c6_rf_phy.h>
#include "wolfHAL_board.h"
#include "test.h"

#define CTRL_CFG_REG        0x0004
#define AUTO_ACK_TX_Msk     (1UL << 0)
#define PROMISCUOUS_Msk     (1UL << 7)
#define INF0_SHORT_ADDR_REG 0x0008
#define INF0_PAN_ID_REG     0x000C
#define INF0_EXT_ADDR0_REG  0x0010
#define INF0_EXT_ADDR1_REG  0x0014
#define CHANNEL_REG         0x0048
#define HOP_Pos             0
#define HOP_Msk             (WHAL_BITMASK(7) << HOP_Pos)
#define TX_POWER_REG        0x004C
#define TX_POWER_Pos        0
#define TX_POWER_Msk        (WHAL_BITMASK(5) << TX_POWER_Pos)
#define ED_CFG_REG          0x0054
#define CCA_THRESHOLD_Pos   0
#define CCA_THRESHOLD_Msk   (WHAL_BITMASK(8) << CCA_THRESHOLD_Pos)
#define CCA_MODE_Pos        14
#define CCA_MODE_Msk        (WHAL_BITMASK(2) << CCA_MODE_Pos)

#define PENDING_TABLE_SZ    16
#define CHANNEL_MIN         11
#define CHANNEL_MAX         26
#define RX_SENSITIVITY_DBM  (-104)
#define SYMBOL_US           16
#define CPU_FREQ_MHZ        160
#define EVENT_WAIT_MS       100
#define CCA_ALWAYS_BUSY_DBM (-127)
#define CCA_NEVER_BUSY_DBM  20

#define EXPECTED_CAPS (WHAL_IEEE802154_CAP_AUTO_ACK | \
                       WHAL_IEEE802154_CAP_ACK_WAIT | \
                       WHAL_IEEE802154_CAP_CSMA_CA | \
                       WHAL_IEEE802154_CAP_RETRANSMIT | \
                       WHAL_IEEE802154_CAP_FRAME_FILTER | \
                       WHAL_IEEE802154_CAP_PROMISCUOUS | \
                       WHAL_IEEE802154_CAP_PENDING_TABLE | \
                       WHAL_IEEE802154_CAP_ENERGY_DETECT | \
                       WHAL_IEEE802154_CAP_CCA)

static volatile bool g_ccaDone;
static volatile bool g_ccaBusy;
static volatile bool g_txDone;
static volatile whal_Ieee802154_TxStatus g_txStatus;
static volatile bool g_edDone;

static void TxConfirm(void *ctx, const whal_Ieee802154_TxInfo *tx)
{
    (void)ctx;

    g_txStatus = tx->status;
    g_txDone = true;
}

static void EdConfirm(void *ctx, int8_t maxRssi)
{
    (void)ctx;
    (void)maxRssi;

    g_edDone = true;
}

static void CcaConfirm(void *ctx, bool busy)
{
    (void)ctx;

    g_ccaBusy = busy;
    g_ccaDone = true;
}

static const whal_Ieee802154_Callbacks g_platformCb = {
    .TxConfirm = TxConfirm,
    .CcaConfirm = CcaConfirm,
    .EdConfirm = EdConfirm,
};

static bool WaitFlag(volatile bool *flag)
{
    for (int i = 0; i < EVENT_WAIT_MS && !*flag; i++) {
        Board_WaitMs(1);
    }
    return *flag;
}

static size_t ReadField(size_t reg, size_t msk, size_t pos)
{
    return whal_GetBits(msk, pos,
                        whal_Reg32_Read(whal_Esp32c6_Ieee802154_Dev.base, reg));
}

static void ExtAddr(uint8_t *addr, size_t n)
{
    for (size_t i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
        addr[i] = (uint8_t)(0xA0 + i);
    }
    addr[WHAL_IEEE802154_EXT_ADDR_SZ - 1] = (uint8_t)n;
}

static whal_Error SetU8(whal_Ieee802154_Attr attr, uint8_t v)
{
    whal_Ieee802154_AttrVal val = { .u8 = v };

    return whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV, attr, &val);
}

static whal_Error SetI8(whal_Ieee802154_Attr attr, int8_t v)
{
    whal_Ieee802154_AttrVal val = { .i8 = v };

    return whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV, attr, &val);
}

static whal_Error SetU16(whal_Ieee802154_Attr attr, uint16_t v)
{
    whal_Ieee802154_AttrVal val = { .u16 = v };

    return whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV, attr, &val);
}

static void CheckTransmit(const uint8_t *frame, size_t len,
                          const whal_Ieee802154_TxCfg *txCfg,
                          whal_Ieee802154_TxStatus expected)
{
    g_txDone = false;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame, len,
                                            txCfg), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(WaitFlag(&g_txDone), true);
    WHAL_ASSERT_EQ(g_txStatus, expected);
}

static void Test_Esp32c6_Ieee802154_Caps(void)
{
    uint32_t caps = 0;

    WHAL_ASSERT_EQ(whal_Ieee802154_GetCaps(BOARD_IEEE802154_DEV, &caps),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(caps, EXPECTED_CAPS);
}

static void Test_Esp32c6_Ieee802154_PendingTableShortFull(void)
{
    uint8_t ext[WHAL_IEEE802154_EXT_ADDR_SZ];

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);

    for (uint16_t i = 0; i < PENDING_TABLE_SZ; i++) {
        WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                           BOARD_IEEE802154_DEV, 0x1000 + i), WHAL_SUCCESS);
    }
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                       BOARD_IEEE802154_DEV, 0x1000 + PENDING_TABLE_SZ),
                   WHAL_ENOTREADY);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(BOARD_IEEE802154_DEV,
                                                        0x1003), WHAL_SUCCESS);

    ExtAddr(ext, 0);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableRemoveShort(BOARD_IEEE802154_DEV,
                                                           0x1003),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                       BOARD_IEEE802154_DEV, 0x1000 + PENDING_TABLE_SZ),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                       BOARD_IEEE802154_DEV, 0x1000 + PENDING_TABLE_SZ + 1),
                   WHAL_ENOTREADY);

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(
                       BOARD_IEEE802154_DEV, 0x1000 + PENDING_TABLE_SZ + 1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_PendingTableExtFull(void)
{
    uint8_t ext[WHAL_IEEE802154_EXT_ADDR_SZ];

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);

    for (size_t i = 0; i < PENDING_TABLE_SZ; i++) {
        ExtAddr(ext, i);
        WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(
                           BOARD_IEEE802154_DEV, ext), WHAL_SUCCESS);
    }
    ExtAddr(ext, PENDING_TABLE_SZ);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext),
                   WHAL_ENOTREADY);
    ExtAddr(ext, 3);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddShort(BOARD_IEEE802154_DEV,
                                                        0x2000), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableRemoveExtended(
                       BOARD_IEEE802154_DEV, ext), WHAL_SUCCESS);
    ExtAddr(ext, PENDING_TABLE_SZ);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext), WHAL_SUCCESS);
    ExtAddr(ext, PENDING_TABLE_SZ + 1);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext),
                   WHAL_ENOTREADY);

    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableAddExtended(BOARD_IEEE802154_DEV,
                                                           ext), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_PendingTableClear(BOARD_IEEE802154_DEV),
                   WHAL_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_AttrLimits(void)
{
    whal_Ieee802154_AttrVal channel;
    whal_Ieee802154_AttrVal ccaMode;
    whal_Ieee802154_AttrVal val;

    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CHANNEL,
                                           &channel), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_MODE,
                                           &ccaMode), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MIN - 1),
                   WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MAX + 1),
                   WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MIN),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MAX),
                   WHAL_SUCCESS);

    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CCA_MODE,
                         WHAL_IEEE802154_CCA_MODE_ED - 1), WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CCA_MODE,
                         WHAL_IEEE802154_CCA_MODE_ED_OR_CARRIER + 1),
                   WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CCA_MODE,
                         WHAL_IEEE802154_CCA_MODE_ED_OR_CARRIER),
                   WHAL_SUCCESS);

    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_RX_SENSITIVITY + 1, 0),
                   WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_RX_SENSITIVITY
                                           + 1, &val), WHAL_ENOTSUP);

    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_RX_SENSITIVITY,
                                           &val), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(val.i8, RX_SENSITIVITY_DBM);

    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CHANNEL,
                                           &channel), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_MODE,
                                           &ccaMode), WHAL_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_ChannelRegister(void)
{
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MAX),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(ReadField(CHANNEL_REG, HOP_Msk, HOP_Pos), 78);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CHANNEL, CHANNEL_MIN),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(ReadField(CHANNEL_REG, HOP_Msk, HOP_Pos), 3);
}

static void Test_Esp32c6_Ieee802154_TxPower(void)
{
    static const struct {
        int8_t request;
        int8_t applied;
        uint8_t index;
    } levels[] = {
        { -15, -15, 3 }, { -13, -15, 3 }, { 0, 0, 8 },
        { 18, 18, 14 }, { 19, 18, 14 }, { 20, 20, 15 },
    };
    static const int8_t unsupported[] = { INT8_MIN, -16, 21, INT8_MAX };
    whal_Ieee802154_AttrVal val;

    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++) {
        WHAL_ASSERT_EQ(SetI8(WHAL_IEEE802154_ATTR_TX_POWER, levels[i].request),
                       WHAL_SUCCESS);
        WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                               WHAL_IEEE802154_ATTR_TX_POWER,
                                               &val), WHAL_SUCCESS);
        WHAL_ASSERT_EQ(val.i8, levels[i].applied);
        WHAL_ASSERT_EQ(ReadField(TX_POWER_REG, TX_POWER_Msk, TX_POWER_Pos),
                       levels[i].index);
    }

    for (size_t i = 0; i < sizeof(unsupported); i++) {
        WHAL_ASSERT_EQ(SetI8(WHAL_IEEE802154_ATTR_TX_POWER, unsupported[i]),
                       WHAL_ENOTSUP);
        WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                               WHAL_IEEE802154_ATTR_TX_POWER,
                                               &val), WHAL_SUCCESS);
        WHAL_ASSERT_EQ(val.i8, 20);
    }
}

static void Test_Esp32c6_Ieee802154_CcaRegister(void)
{
    static const struct {
        uint8_t mode;
        uint8_t field;
    } modes[] = {
        { WHAL_IEEE802154_CCA_MODE_CARRIER, 0 },
        { WHAL_IEEE802154_CCA_MODE_ED_OR_CARRIER, 2 },
        { WHAL_IEEE802154_CCA_MODE_ED_AND_CARRIER, 3 },
        { WHAL_IEEE802154_CCA_MODE_ED, 1 },
    };
    whal_Ieee802154_AttrVal threshold;

    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_CCA_MODE, modes[i].mode),
                       WHAL_SUCCESS);
        WHAL_ASSERT_EQ(ReadField(ED_CFG_REG, CCA_MODE_Msk, CCA_MODE_Pos),
                       modes[i].field);
    }

    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(SetI8(WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD, -75),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(ReadField(ED_CFG_REG, CCA_THRESHOLD_Msk, CCA_THRESHOLD_Pos),
                   0xB5);
    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_AddressRegisters(void)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    whal_Ieee802154_AttrVal val = {
        .bytes = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF },
    };

    WHAL_ASSERT_EQ(SetU16(WHAL_IEEE802154_ATTR_PAN_ID, 0xBEEF), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(SetU16(WHAL_IEEE802154_ATTR_SHORT_ADDR, 0x1234),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_EXT_ADDR, &val),
                   WHAL_SUCCESS);

    WHAL_ASSERT_EQ(whal_Reg32_Read(base, INF0_PAN_ID_REG) & 0xFFFF, 0xBEEF);
    WHAL_ASSERT_EQ(whal_Reg32_Read(base, INF0_SHORT_ADDR_REG) & 0xFFFF, 0x1234);
    WHAL_ASSERT_EQ(whal_Reg32_Read(base, INF0_EXT_ADDR0_REG), 0x67452301);
    WHAL_ASSERT_EQ(whal_Reg32_Read(base, INF0_EXT_ADDR1_REG), 0xEFCDAB89);
}

static void Test_Esp32c6_Ieee802154_PromiscuousRegister(void)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;

    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_PROMISCUOUS, 1), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(base, CTRL_CFG_REG) &
                   (PROMISCUOUS_Msk | AUTO_ACK_TX_Msk), PROMISCUOUS_Msk);
    WHAL_ASSERT_EQ(SetU8(WHAL_IEEE802154_ATTR_PROMISCUOUS, 0), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(base, CTRL_CFG_REG) &
                   (PROMISCUOUS_Msk | AUTO_ACK_TX_Msk), AUTO_ACK_TX_Msk);
}

static void Test_Esp32c6_Ieee802154_Rssi(void)
{
    int8_t rssi = 0;

    WHAL_ASSERT_EQ(whal_Ieee802154_GetRssi(BOARD_IEEE802154_DEV, &rssi),
                   WHAL_SUCCESS);
    whal_Test_Printf("  signal strength: %d dBm\n", rssi);
}

static void CheckCca(int8_t thresholdDbm, bool expectBusy)
{
    whal_Ieee802154_AttrVal val = { .i8 = thresholdDbm };

    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &val), WHAL_SUCCESS);

    g_ccaDone = false;
    WHAL_ASSERT_EQ(whal_Ieee802154_Cca(BOARD_IEEE802154_DEV), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(WaitFlag(&g_ccaDone), true);
    WHAL_ASSERT_EQ(g_ccaBusy, expectBusy);
}

static void Test_Esp32c6_Ieee802154_CcaThreshold(void)
{
    whal_Ieee802154_AttrVal threshold;

    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);

    CheckCca(CCA_ALWAYS_BUSY_DBM, true);
    CheckCca(CCA_NEVER_BUSY_DBM, false);

    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_ChannelAccessFailure(void)
{
    static const uint8_t backoffs[] = { 0, 5 };
    static const uint8_t frame[] = {
        0x41, 0x88, 0x00, 0xEF, 0xBE, 0xFF, 0xFF, 0x34, 0x12,
    };
    whal_Ieee802154_TxCfg txCfg = {
        .csmaCa = true,
        .minBe = 3,
        .maxBe = 5,
    };
    whal_Ieee802154_AttrVal threshold;

    WHAL_ASSERT_EQ(whal_Ieee802154_GetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);

    WHAL_ASSERT_EQ(SetI8(WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                         CCA_ALWAYS_BUSY_DBM), WHAL_SUCCESS);
    for (size_t i = 0; i < sizeof(backoffs); i++) {
        txCfg.maxCsmaBackoffs = backoffs[i];
        CheckTransmit(frame, sizeof(frame), &txCfg,
                      WHAL_IEEE802154_TX_CHANNEL_ACCESS_FAILURE);
    }

    WHAL_ASSERT_EQ(SetI8(WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                         CCA_NEVER_BUSY_DBM), WHAL_SUCCESS);
    CheckTransmit(frame, sizeof(frame), &txCfg, WHAL_IEEE802154_TX_SUCCESS);

    WHAL_ASSERT_EQ(whal_Ieee802154_SetAttr(BOARD_IEEE802154_DEV,
                                           WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD,
                                           &threshold), WHAL_SUCCESS);
}

/* Bit 5 of a Multipurpose frame is not an ACK request. */
static void Test_Esp32c6_Ieee802154_TransmitMultipurpose(void)
{
    static const uint8_t frame[] = { 0x25, 0x00, 0xFF, 0xFF, 'w', 'h' };
    const whal_Ieee802154_TxCfg txCfg = { 0 };

    CheckTransmit(frame, sizeof(frame), &txCfg, WHAL_IEEE802154_TX_SUCCESS);
    CheckTransmit(frame, sizeof(frame), &txCfg, WHAL_IEEE802154_TX_SUCCESS);
}

static void Test_Esp32c6_Ieee802154_EdLimits(void)
{
    static const uint8_t symbols[] = { 1, 8, 9 };

    WHAL_ASSERT_EQ(whal_Ieee802154_EnergyDetect(BOARD_IEEE802154_DEV, 0),
                   WHAL_ENOTSUP);
    WHAL_ASSERT_EQ(whal_Ieee802154_EnergyDetect(BOARD_IEEE802154_DEV,
                                                SYMBOL_US - 1), WHAL_ENOTSUP);

    for (size_t i = 0; i < sizeof(symbols); i++) {
        g_edDone = false;
        WHAL_ASSERT_EQ(whal_Ieee802154_EnergyDetect(BOARD_IEEE802154_DEV,
                                                    symbols[i] * SYMBOL_US),
                       WHAL_SUCCESS);
        WHAL_ASSERT_EQ(WaitFlag(&g_edDone), true);
    }
}

static void Test_Esp32c6_Ieee802154_TxCfgLimits(void)
{
    const whal_Ieee802154_TxCfg valid = {
        .csmaCa = true,
        .maxCsmaBackoffs = 4,
        .minBe = 3,
        .maxBe = 5,
        .maxFrameRetries = 3,
    };
    whal_Ieee802154_TxCfg txCfg;
    uint8_t frame[] = { 0x41, 0x88, 0x00, 0xEF, 0xBE, 0xFF, 0xFF, 0x34, 0x12 };

    txCfg = valid;
    txCfg.maxCsmaBackoffs = 6;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);

    txCfg = valid;
    txCfg.maxBe = 2;
    txCfg.minBe = 2;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);

    txCfg = valid;
    txCfg.maxBe = 9;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);

    txCfg = valid;
    txCfg.minBe = 6;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);

    txCfg = valid;
    txCfg.maxFrameRetries = 8;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);

    txCfg = valid;
    txCfg.csmaCa = false;
    txCfg.maxFrameRetries = 8;
    WHAL_ASSERT_EQ(whal_Ieee802154_Transmit(BOARD_IEEE802154_DEV, frame,
                                            sizeof(frame), &txCfg),
                   WHAL_ENOTSUP);
}

static void Test_Esp32c6_Ieee802154_PowerCycle(void)
{
    static const whal_Esp32c6_Clock_ModemClk clk = {
        WHAL_ESP32C6_IEEE802154_MODEM_CLK
    };
    static const uint8_t frame[] = {
        0x41, 0x88, 0x00, 0xEF, 0xBE, 0xFF, 0xFF, 0x34, 0x12,
    };
    const whal_Ieee802154_TxCfg txCfg = { 0 };
    int8_t rssi;

    WHAL_ASSERT_EQ(whal_Ieee802154_Deinit(BOARD_IEEE802154_DEV), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Esp32c6_RfPhy_Disable(), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Esp32c6_Clock_DisableModemClk(&clk), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(clk.base, clk.clkReg) & clk.clkEnMsk, 0);
    WHAL_ASSERT_EQ(whal_Ieee802154_GetRssi(BOARD_IEEE802154_DEV, &rssi),
                   WHAL_ENOTREADY);

    WHAL_ASSERT_EQ(whal_Esp32c6_Clock_EnableModemClk(&clk), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Reg32_Read(clk.base, clk.clkReg) & clk.clkEnMsk,
                   clk.clkEnMsk);
    WHAL_ASSERT_EQ(whal_Esp32c6_RfPhy_Enable(CPU_FREQ_MHZ), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Esp32c6_RfPhy_EnableBtBb(), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ieee802154_Init(BOARD_IEEE802154_DEV), WHAL_SUCCESS);

    CheckTransmit(frame, sizeof(frame), &txCfg, WHAL_IEEE802154_TX_SUCCESS);
}

void whal_Test_Ieee802154_Platform(void)
{
    Board_Ieee802154SetCallbacks(&g_platformCb, NULL);

    WHAL_TEST_SUITE_START("ieee802154_platform");
    WHAL_TEST(Test_Esp32c6_Ieee802154_Caps);
    WHAL_TEST(Test_Esp32c6_Ieee802154_PendingTableShortFull);
    WHAL_TEST(Test_Esp32c6_Ieee802154_PendingTableExtFull);
    WHAL_TEST(Test_Esp32c6_Ieee802154_AttrLimits);
    WHAL_TEST(Test_Esp32c6_Ieee802154_ChannelRegister);
    WHAL_TEST(Test_Esp32c6_Ieee802154_TxPower);
    WHAL_TEST(Test_Esp32c6_Ieee802154_CcaRegister);
    WHAL_TEST(Test_Esp32c6_Ieee802154_AddressRegisters);
    WHAL_TEST(Test_Esp32c6_Ieee802154_PromiscuousRegister);
    WHAL_TEST(Test_Esp32c6_Ieee802154_Rssi);
    WHAL_TEST(Test_Esp32c6_Ieee802154_CcaThreshold);
    WHAL_TEST(Test_Esp32c6_Ieee802154_ChannelAccessFailure);
    WHAL_TEST(Test_Esp32c6_Ieee802154_TransmitMultipurpose);
    WHAL_TEST(Test_Esp32c6_Ieee802154_EdLimits);
    WHAL_TEST(Test_Esp32c6_Ieee802154_TxCfgLimits);
    WHAL_TEST(Test_Esp32c6_Ieee802154_PowerCycle);
    WHAL_TEST_SUITE_END();

    Board_Ieee802154SetCallbacks(NULL, NULL);
}
