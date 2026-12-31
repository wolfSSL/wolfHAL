/* esp32c6_ieee802154.c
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

#include "wolfHAL_board.h"  /* provides WHAL_CFG_ESP32C6_IEEE802154_DEV initializer */
#include <wolfHAL/ieee802154/esp32c6_ieee802154.h>
#include <wolfHAL/ieee802154/ieee802154.h>
#include <wolfHAL/error.h>
#include <wolfHAL/reg.h>
#include <wolfHAL/bitops.h>

const whal_Ieee802154 whal_Esp32c6_Ieee802154_Dev = WHAL_CFG_ESP32C6_IEEE802154_DEV;

/* 802.15.4 MAC registers. The block is not in the TRM; offsets follow
 * Espressif's register description in ESP-IDF. */

#define COMMAND_REG                     0x0000
#define CMD_TX_START                    0x41
#define CMD_RX_START                    0x42
#define CMD_CCA_TX_START                0x43
#define CMD_ED_START                    0x44
#define CMD_STOP                        0x45
#define CMD_TIMER0_START                0x4C
#define CMD_TIMER0_STOP                 0x4D
#define CMD_TIMER1_START                0x4E
#define CMD_TIMER1_STOP                 0x4F

#define CTRL_CFG_REG                    0x0004
#define AUTO_ACK_TX_Msk                 (1UL << 0)
#define AUTO_ACK_RX_Msk                 (1UL << 3)
#define COORDINATOR_Msk                 (1UL << 6)
#define PROMISCUOUS_Msk                 (1UL << 7)
#define PENDING_ENHANCE_Msk             (1UL << 12)
#define MULTIPAN_Pos                    28
#define MULTIPAN_Msk                    (WHAL_BITMASK(4) << MULTIPAN_Pos)

#define INF0_SHORT_ADDR_REG             0x0008
#define INF0_PAN_ID_REG                 0x000C
#define INF0_EXT_ADDR0_REG              0x0010
#define INF0_EXT_ADDR1_REG              0x0014

#define CHANNEL_REG                     0x0048
#define HOP_Pos                         0
#define HOP_Msk                         (WHAL_BITMASK(7) << HOP_Pos)

#define TX_POWER_REG                    0x004C
#define TX_POWER_Pos                    0
#define TX_POWER_Msk                    (WHAL_BITMASK(5) << TX_POWER_Pos)

#define ED_DURATION_REG                 0x0050
#define ED_DURATION_Pos                 0
#define ED_DURATION_Msk                 (WHAL_BITMASK(24) << ED_DURATION_Pos)

#define ED_CFG_REG                      0x0054
#define CCA_THRESHOLD_Pos               0
#define CCA_THRESHOLD_Msk               (WHAL_BITMASK(8) << CCA_THRESHOLD_Pos)
#define ED_PWR_SEL_AVG_Msk              (1UL << 13)
#define CCA_MODE_Pos                    14
#define CCA_MODE_Msk                    (WHAL_BITMASK(2) << CCA_MODE_Pos)
#define ED_RSS_Pos                      16
#define ED_RSS_Msk                      (WHAL_BITMASK(8) << ED_RSS_Pos)
#define CCA_BUSY_Msk                    (1UL << 24)

/* Hardware CCA mode encoding. */
#define CCA_CARRIER                     0
#define CCA_ED                          1
#define CCA_CARRIER_OR_ED               2
#define CCA_CARRIER_AND_ED              3

#define EVENT_EN_REG                    0x0060
#define EVENT_STATUS_REG                0x0064
#define EVT_TX_DONE                     (1UL << 0)
#define EVT_RX_DONE                     (1UL << 1)
#define EVT_ACK_TX_DONE                 (1UL << 2)
#define EVT_ACK_RX_DONE                 (1UL << 3)
#define EVT_RX_ABORT                    (1UL << 4)
#define EVT_TX_ABORT                    (1UL << 5)
#define EVT_ED_DONE                     (1UL << 6)
#define EVT_TIMER0                      (1UL << 8)
#define EVT_TIMER1                      (1UL << 9)
#define EVT_ALL                         WHAL_BITMASK(13)

#define RX_ABORT_EN_REG                 0x0068
#define ACK_PENDING_REG                 0x006C
#define ACK_PENDING_Msk                 (1UL << 0)

#define COEX_PTI_REG                    0x0070
#define COEX_PTI_DISABLED               0x33

#define TX_ABORT_EN_REG                 0x0078

/* Abort reasons are reported as a number; the enable registers take bit
 * (reason - 1). */
#define ABORT_BIT(reason)               (1UL << ((reason) - 1))

#define RX_STATUS_REG                   0x0080
#define RX_ABORT_Pos                    4
#define RX_ABORT_Msk                    (WHAL_BITMASK(5) << RX_ABORT_Pos)
#define RX_STATE_Pos                    16
#define RX_STATE_Msk                    (WHAL_BITMASK(3) << RX_STATE_Pos)
#define RX_STATE_SFD                    1

#define RX_ABORT_TX_ACK_TIMEOUT         16
#define RX_ABORT_TX_ACK_COEX_BREAK      18

#define TX_STATUS_REG                   0x0084
#define TX_ABORT_Pos                    4
#define TX_ABORT_Msk                    (WHAL_BITMASK(5) << TX_ABORT_Pos)

#define TX_ABORT_RX_ACK_SFD_TIMEOUT     2
#define TX_ABORT_RX_ACK_RESTART         9
#define TX_ABORT_RX_ACK_TIMEOUT         16
#define TX_ABORT_TX_STOP                17
#define TX_ABORT_TX_COEX_BREAK          18
#define TX_ABORT_TX_SECURITY_ERROR      19
#define TX_ABORT_CCA_FAILED             24
#define TX_ABORT_CCA_BUSY               25

#define TIME0_THRESHOLD_REG             0x00A8
#define TIME1_THRESHOLD_REG             0x00B0

#define TXDMA_ADDR_REG                  0x00D0
#define RXDMA_ADDR_REG                  0x00E0

#define SEC_CTRL_REG                    0x0128
#define SEC_EN_Msk                      (1UL << 0)

/* 2450 MHz band: channel k is at 2405 + 5(k - 11) MHz; the HOP field counts
 * MHz above 2402. */
#define CHANNEL_MIN                     11
#define CHANNEL_MAX                     26
#define CHANNEL_TO_HOP(ch)              (((ch) - CHANNEL_MIN) * 5 + 3)

/* TX power index: 3 (-15 dBm) to 14 (+18 dBm) in 3 dB steps; 15 is +20 dBm. */
#define TX_POWER_DBM_MIN                (-15)
#define TX_POWER_DBM_MAX                20
#define TX_POWER_DBM_STEP               3
#define TX_POWER_IDX_MIN                3
#define TX_POWER_IDX_MAX                15

#define RX_SENSITIVITY_DBM              (-104)
#define SYMBOL_US                       16
#define CCA_SYMBOLS                     8
#define ED_SYMBOLS                      8
#define UNIT_BACKOFF_US                 (20 * SYMBOL_US)
#define ACK_WAIT_LIMIT_US               200000
#define PENDING_TABLE_SZ                16
#define BB_TX_ON_DELAY                  50

/* Frame control field. */
#define FCF_FRAME_TYPE_Msk              0x0007
#define FCF_FRAME_TYPE_ACK              2
#define FCF_FRAME_TYPE_COMMAND          3 /* Highest type the MAC processes */
#define FCF_SECURITY_Msk                0x0008
#define FCF_ACK_REQUEST_Msk             0x0020
#define FCF_PAN_ID_COMP_Msk             0x0040
#define FCF_DST_MODE_Pos                10
#define FCF_VERSION_Pos                 12
#define FCF_SRC_MODE_Pos                14
#define FCF_ADDR_MODE_NONE              0
#define FCF_ADDR_MODE_SHORT             2
#define FCF_VERSION_2006                1

#define SEC_KEY_ID_MODE_Pos             3
#define SEC_FRAME_COUNTER_SZ            4
#define COMMAND_DATA_REQUEST            0x04

/* Espressif baseband library entry points (libbtbb.a). */
extern void bt_bb_set_zb_tx_on_delay(uint16_t delay);
extern uint32_t bt_bb_get_cur_rx_info(void);
extern void ieee802154_txon_delay_set(void);

typedef enum {
    STATE_OFF,
    STATE_IDLE,
    STATE_RX,
    STATE_TX_BACKOFF,
    STATE_TX_CCA,
    STATE_TX,
    STATE_RX_ACK,
    STATE_TX_ACK,
    STATE_CCA,
    STATE_ED,
} State;

typedef struct {
    uint8_t channel;
    int8_t txPower;
    uint8_t ccaMode;
    int8_t ccaThreshold;
    uint16_t panId;
    uint16_t shortAddr;
    uint8_t extAddr[WHAL_IEEE802154_EXT_ADDR_SZ];
    bool promiscuous;
    bool rxOnWhenIdle;
} Pib;

typedef struct {
    bool enabled;
    uint32_t shortUsed;
    uint32_t extUsed;
    uint16_t shortAddr[PENDING_TABLE_SZ];
    uint8_t extAddr[PENDING_TABLE_SZ][WHAL_IEEE802154_EXT_ADDR_SZ];
} PendingTable;

typedef struct {
    whal_Ieee802154_TxCfg cfg;
    bool ackRequested;
    uint8_t nb;
    uint8_t be;
    uint8_t retries;
} Tx;

typedef struct {
    uint32_t symbolsLeft;
    int8_t maxRss;
} Ed;

static volatile State s_state;
static Pib s_pib;
static PendingTable s_pending;
static Tx s_tx;
static Ed s_ed;
static uint32_t s_rngState;

/* DMA buffers: byte 0 is the PHY header (frame length including FCS). The
 * receive buffer holds RSSI and LQI where the FCS would be. */
static uint8_t s_txBuf[1 + WHAL_IEEE802154_FRAME_MAX + 2];
static uint8_t s_rxBuf[1 + WHAL_IEEE802154_FRAME_MAX + 2];

#ifdef WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING
#define whal_Esp32c6_Ieee802154_Init \
    whal_Ieee802154_Init
#define whal_Esp32c6_Ieee802154_Deinit \
    whal_Ieee802154_Deinit
#define whal_Esp32c6_Ieee802154_GetCaps \
    whal_Ieee802154_GetCaps
#define whal_Esp32c6_Ieee802154_SetAttr \
    whal_Ieee802154_SetAttr
#define whal_Esp32c6_Ieee802154_GetAttr \
    whal_Ieee802154_GetAttr
#define whal_Esp32c6_Ieee802154_Transmit \
    whal_Ieee802154_Transmit
#define whal_Esp32c6_Ieee802154_GetRssi \
    whal_Ieee802154_GetRssi
#define whal_Esp32c6_Ieee802154_Cca \
    whal_Ieee802154_Cca
#define whal_Esp32c6_Ieee802154_EnergyDetect \
    whal_Ieee802154_EnergyDetect
#define whal_Esp32c6_Ieee802154_PendingTableEnable \
    whal_Ieee802154_PendingTableEnable
#define whal_Esp32c6_Ieee802154_PendingTableAddShort \
    whal_Ieee802154_PendingTableAddShort
#define whal_Esp32c6_Ieee802154_PendingTableAddExtended \
    whal_Ieee802154_PendingTableAddExtended
#define whal_Esp32c6_Ieee802154_PendingTableRemoveShort \
    whal_Ieee802154_PendingTableRemoveShort
#define whal_Esp32c6_Ieee802154_PendingTableRemoveExtended \
    whal_Ieee802154_PendingTableRemoveExtended
#define whal_Esp32c6_Ieee802154_PendingTableClear \
    whal_Ieee802154_PendingTableClear
#endif /* WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING */

static size_t Esp32c6_Ieee802154_IrqSave(void)
{
    size_t mstatus;

    __asm__ volatile("csrrc %0, mstatus, %1"
                     : "=r"(mstatus) : "r"(1UL << 3) : "memory");

    return mstatus;
}

static void Esp32c6_Ieee802154_IrqRestore(size_t mstatus)
{
    __asm__ volatile("csrs mstatus, %0"
                     :: "r"(mstatus & (1UL << 3)) : "memory");
}

static uint32_t Esp32c6_Ieee802154_Random(void)
{
    uint32_t x = s_rngState;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rngState = x;

    return x;
}

static void Esp32c6_Ieee802154_Cmd(uintptr_t base, uint32_t cmd)
{
    whal_Reg32_Write(base, COMMAND_REG, cmd);
}

static uint8_t Esp32c6_Ieee802154_PowerIndex(int8_t dbm)
{
    if (dbm == TX_POWER_DBM_MAX) {
        return TX_POWER_IDX_MAX;
    }
    return (uint8_t)((dbm - TX_POWER_DBM_MIN) / TX_POWER_DBM_STEP +
                     TX_POWER_IDX_MIN);
}

static void Esp32c6_Ieee802154_ApplyPib(uintptr_t base)
{
    static const uint8_t ccaModeMap[] = {
        [WHAL_IEEE802154_CCA_MODE_ED] = CCA_ED,
        [WHAL_IEEE802154_CCA_MODE_CARRIER] = CCA_CARRIER,
        [WHAL_IEEE802154_CCA_MODE_ED_AND_CARRIER] = CCA_CARRIER_AND_ED,
        [WHAL_IEEE802154_CCA_MODE_ED_OR_CARRIER] = CCA_CARRIER_OR_ED,
    };
    const uint8_t *ext = s_pib.extAddr;

    whal_Reg32_Update(base, CHANNEL_REG, HOP_Msk,
                      whal_SetBits(HOP_Msk, HOP_Pos,
                                   CHANNEL_TO_HOP(s_pib.channel)));
    whal_Reg32_Update(base, TX_POWER_REG, TX_POWER_Msk,
                      whal_SetBits(TX_POWER_Msk, TX_POWER_Pos,
                                   Esp32c6_Ieee802154_PowerIndex(s_pib.txPower)));
    whal_Reg32_Update(base, ED_CFG_REG,
                      CCA_MODE_Msk | CCA_THRESHOLD_Msk,
                      whal_SetBits(CCA_MODE_Msk, CCA_MODE_Pos,
                                   ccaModeMap[s_pib.ccaMode]) |
                      whal_SetBits(CCA_THRESHOLD_Msk, CCA_THRESHOLD_Pos,
                                   (uint8_t)s_pib.ccaThreshold));

    whal_Reg32_Write(base, INF0_PAN_ID_REG, s_pib.panId);
    whal_Reg32_Write(base, INF0_SHORT_ADDR_REG, s_pib.shortAddr);
    whal_Reg32_Write(base, INF0_EXT_ADDR0_REG,
                     (uint32_t)ext[0] | ((uint32_t)ext[1] << 8) |
                     ((uint32_t)ext[2] << 16) | ((uint32_t)ext[3] << 24));
    whal_Reg32_Write(base, INF0_EXT_ADDR1_REG,
                     (uint32_t)ext[4] | ((uint32_t)ext[5] << 8) |
                     ((uint32_t)ext[6] << 16) | ((uint32_t)ext[7] << 24));

    whal_Reg32_Update(base, CTRL_CFG_REG,
                      AUTO_ACK_TX_Msk | AUTO_ACK_RX_Msk |
                      COORDINATOR_Msk | PROMISCUOUS_Msk |
                      PENDING_ENHANCE_Msk | MULTIPAN_Msk,
                      AUTO_ACK_RX_Msk |
                      (s_pib.promiscuous ? PROMISCUOUS_Msk :
                                           AUTO_ACK_TX_Msk) |
                      whal_SetBits(MULTIPAN_Msk, MULTIPAN_Pos, 1));
}

static void Esp32c6_Ieee802154_StartRx(uintptr_t base)
{
    whal_Reg32_Write(base, RXDMA_ADDR_REG, (uint32_t)(size_t)s_rxBuf);
    Esp32c6_Ieee802154_Cmd(base, CMD_RX_START);
    s_state = STATE_RX;
}

static void Esp32c6_Ieee802154_Stop(uintptr_t base)
{
    Esp32c6_Ieee802154_Cmd(base, CMD_STOP);
    Esp32c6_Ieee802154_Cmd(base, CMD_TIMER0_STOP);
    Esp32c6_Ieee802154_Cmd(base, CMD_TIMER1_STOP);
    whal_Reg32_Update(base, EVENT_EN_REG, EVT_TIMER0, 0);
    whal_Reg32_Write(base, EVENT_STATUS_REG, EVT_ALL);
    s_state = STATE_IDLE;
}

/* RX_STATUS is read first so a frame ending between the reads is still seen. */
static bool Esp32c6_Ieee802154_RxBusy(uintptr_t base)
{
    return s_state == STATE_RX &&
           (whal_GetBits(RX_STATE_Msk, RX_STATE_Pos,
                         whal_Reg32_Read(base, RX_STATUS_REG)) > RX_STATE_SFD ||
            (whal_Reg32_Read(base, EVENT_STATUS_REG) & EVT_RX_DONE));
}

static void Esp32c6_Ieee802154_Idle(uintptr_t base)
{
    Esp32c6_Ieee802154_ApplyPib(base);
    if (s_pib.rxOnWhenIdle) {
        Esp32c6_Ieee802154_StartRx(base);
    } else {
        s_state = STATE_IDLE;
    }
}

/* Return to the idle state after a callback, unless it started an
 * operation. */
static void Esp32c6_Ieee802154_Resume(uintptr_t base)
{
    if (s_state == STATE_IDLE) {
        Esp32c6_Ieee802154_Idle(base);
    }
}

static void Esp32c6_Ieee802154_StartTimer(uintptr_t base, size_t thresholdReg,
                                          uint32_t startCmd, uint32_t us)
{
    whal_Reg32_Write(base, thresholdReg, us);
    Esp32c6_Ieee802154_Cmd(base, startCmd);
}

static void Esp32c6_Ieee802154_EdStep(uintptr_t base)
{
    uint32_t symbols = s_ed.symbolsLeft < ED_SYMBOLS ?
                       s_ed.symbolsLeft : ED_SYMBOLS;

    s_ed.symbolsLeft -= symbols;
    whal_Reg32_Update(base, ED_DURATION_REG, ED_DURATION_Msk, symbols);
    Esp32c6_Ieee802154_Cmd(base, CMD_ED_START);
    s_state = STATE_ED;
}

static void Esp32c6_Ieee802154_TxAttempt(uintptr_t base)
{
    uint32_t slots;

    whal_Reg32_Write(base, TXDMA_ADDR_REG, (uint32_t)(size_t)s_txBuf);
    if (s_tx.ackRequested) {
        whal_Reg32_Write(base, RXDMA_ADDR_REG, (uint32_t)(size_t)s_rxBuf);
    }

    if (!s_tx.cfg.csmaCa) {
        Esp32c6_Ieee802154_Cmd(base, CMD_TX_START);
        s_state = STATE_TX;
        return;
    }

    slots = Esp32c6_Ieee802154_Random() & WHAL_BITMASK(s_tx.be);
    if (slots == 0) {
        whal_Reg32_Update(base, ED_DURATION_REG, ED_DURATION_Msk,
                          CCA_SYMBOLS);
        Esp32c6_Ieee802154_Cmd(base, CMD_CCA_TX_START);
        s_state = STATE_TX_CCA;
    } else {
        Esp32c6_Ieee802154_StartTimer(base, TIME1_THRESHOLD_REG,
                                      CMD_TIMER1_START,
                                      slots * UNIT_BACKOFF_US);
        s_state = STATE_TX_BACKOFF;
    }
}

static void Esp32c6_Ieee802154_TxConfirm(uintptr_t base,
                                         whal_Ieee802154_TxStatus status,
                                         const uint8_t *ack, size_t ackLen,
                                         const whal_Ieee802154_Callbacks *cb,
                                         void *ctx)
{
    whal_Ieee802154_TxInfo tx;

    s_state = STATE_IDLE;
    if (cb && cb->TxConfirm) {
        tx.status = status;
        tx.ack = ack;
        tx.ackLen = ackLen;
        cb->TxConfirm(ctx, &tx);
    }
    Esp32c6_Ieee802154_Resume(base);
}

static void Esp32c6_Ieee802154_TxChannelBusy(uintptr_t base,
                                             const whal_Ieee802154_Callbacks *cb,
                                             void *ctx)
{
    s_tx.nb++;
    s_tx.be = s_tx.be < s_tx.cfg.maxBe ? s_tx.be + 1 : s_tx.cfg.maxBe;
    if (s_tx.nb > s_tx.cfg.maxCsmaBackoffs) {
        Esp32c6_Ieee802154_TxConfirm(base,
                                     WHAL_IEEE802154_TX_CHANNEL_ACCESS_FAILURE,
                                     NULL, 0, cb, ctx);
        return;
    }
    Esp32c6_Ieee802154_TxAttempt(base);
}

static void Esp32c6_Ieee802154_TxNoAck(uintptr_t base,
                                       const whal_Ieee802154_Callbacks *cb,
                                       void *ctx)
{
    Esp32c6_Ieee802154_Cmd(base, CMD_TIMER0_STOP);
    whal_Reg32_Update(base, EVENT_EN_REG, EVT_TIMER0, 0);

    if (s_tx.retries < s_tx.cfg.maxFrameRetries) {
        s_tx.retries++;
        s_tx.nb = 0;
        s_tx.be = s_tx.cfg.minBe;
        Esp32c6_Ieee802154_TxAttempt(base);
        return;
    }
    Esp32c6_Ieee802154_TxConfirm(base, WHAL_IEEE802154_TX_NO_ACK, NULL, 0,
                                 cb, ctx);
}

/* Find the source address of a 2003/2006 frame. Returns its length (2 or 8)
 * or 0 if the frame carries none. */
static size_t Esp32c6_Ieee802154_SrcAddr(const uint8_t *frame, size_t len,
                                         const uint8_t **addr)
{
    uint16_t fcf;
    uint8_t dstMode;
    uint8_t srcMode;
    size_t off = 3;
    size_t srcLen;

    if (len < 3) {
        return 0;
    }

    fcf = (uint16_t)(frame[0] | (frame[1] << 8));
    dstMode = (fcf >> FCF_DST_MODE_Pos) & 0x3;
    srcMode = (fcf >> FCF_SRC_MODE_Pos) & 0x3;
    if (srcMode == FCF_ADDR_MODE_NONE) {
        return 0;
    }

    if (dstMode != FCF_ADDR_MODE_NONE) {
        off += 2 + (dstMode == FCF_ADDR_MODE_SHORT ? 2 : 8);
    }
    if (!(fcf & FCF_PAN_ID_COMP_Msk) || dstMode == FCF_ADDR_MODE_NONE) {
        off += 2;
    }

    srcLen = srcMode == FCF_ADDR_MODE_SHORT ? 2 : 8;
    if (off + srcLen > len) {
        return 0;
    }

    *addr = &frame[off];
    return srcLen;
}

static bool Esp32c6_Ieee802154_IsDataRequest(const uint8_t *frame, size_t len)
{
    static const uint8_t keyIdSz[] = { 0, 1, 5, 9 };
    const uint8_t *addr;
    size_t addrLen;
    size_t off;

    addrLen = Esp32c6_Ieee802154_SrcAddr(frame, len, &addr);
    if (addrLen == 0 ||
        (frame[0] & FCF_FRAME_TYPE_Msk) != FCF_FRAME_TYPE_COMMAND) {
        return false;
    }

    off = (size_t)(addr - frame) + addrLen;
    if ((frame[0] & FCF_SECURITY_Msk) && off < len) {
        off += 1 + SEC_FRAME_COUNTER_SZ +
               keyIdSz[(frame[off] >> SEC_KEY_ID_MODE_Pos) & 0x3];
    }

    return off < len && frame[off] == COMMAND_DATA_REQUEST;
}

static bool Esp32c6_Ieee802154_PendingLookup(const uint8_t *frame, size_t len)
{
    const uint8_t *addr;
    size_t addrLen;
    size_t i;

    if (!Esp32c6_Ieee802154_IsDataRequest(frame, len)) {
        return false;
    }

    if (!s_pending.enabled) {
        return true;
    }

    addrLen = Esp32c6_Ieee802154_SrcAddr(frame, len, &addr);
    if (addrLen == 2) {
        uint16_t shortAddr = (uint16_t)(addr[0] | (addr[1] << 8));

        for (i = 0; i < PENDING_TABLE_SZ; i++) {
            if ((s_pending.shortUsed & (1UL << i)) &&
                s_pending.shortAddr[i] == shortAddr) {
                return true;
            }
        }
    } else if (addrLen == 8) {
        for (i = 0; i < PENDING_TABLE_SZ; i++) {
            size_t j;

            if (!(s_pending.extUsed & (1UL << i))) {
                continue;
            }
            for (j = 0; j < WHAL_IEEE802154_EXT_ADDR_SZ; j++) {
                if (s_pending.extAddr[i][j] != addr[j]) {
                    break;
                }
            }
            if (j == WHAL_IEEE802154_EXT_ADDR_SZ) {
                return true;
            }
        }
    }

    return false;
}

static bool Esp32c6_Ieee802154_RxSendsAck(uintptr_t base)
{
    const uint8_t *frame = &s_rxBuf[1];
    uint16_t fcf;

    if ((s_rxBuf[0] & 0x7F) < 4) {
        return false;
    }

    fcf = (uint16_t)(frame[0] | (frame[1] << 8));
    return (fcf & FCF_ACK_REQUEST_Msk) &&
           ((fcf >> FCF_VERSION_Pos) & 0x3) <= FCF_VERSION_2006 &&
           (fcf & FCF_FRAME_TYPE_Msk) <= FCF_FRAME_TYPE_COMMAND &&
           (fcf & FCF_FRAME_TYPE_Msk) != FCF_FRAME_TYPE_ACK &&
           (whal_Reg32_Read(base, CTRL_CFG_REG) & AUTO_ACK_TX_Msk);
}

static void Esp32c6_Ieee802154_RxDeliver(uintptr_t base,
                                         const whal_Ieee802154_Callbacks *cb,
                                         void *ctx, bool ackFramePending)
{
    whal_Ieee802154_RxInfo rx;
    uint8_t phr = s_rxBuf[0] & 0x7F;

    s_state = STATE_IDLE;
    if (phr >= 3 && cb && cb->RxIndication) {
        rx.frame = &s_rxBuf[1];
        rx.len = phr - 2;
        rx.rssi = (int8_t)s_rxBuf[phr - 1];
        rx.lqi = s_rxBuf[phr];
        rx.ackFramePending = ackFramePending;
        cb->RxIndication(ctx, &rx);
    }
    Esp32c6_Ieee802154_Resume(base);
}

whal_Error whal_Esp32c6_Ieee802154_Init(whal_Ieee802154 *radioDev)
{
    const whal_Esp32c6_Ieee802154_Cfg *cfg =
        (const whal_Esp32c6_Ieee802154_Cfg *)whal_Esp32c6_Ieee802154_Dev.cfg;
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    size_t i;
    (void)radioDev;

    bt_bb_set_zb_tx_on_delay(BB_TX_ON_DELAY);

    s_pib.channel = CHANNEL_MIN;
    s_pib.txPower = TX_POWER_DBM_MAX;
    s_pib.ccaMode = WHAL_IEEE802154_CCA_MODE_ED;
    s_pib.ccaThreshold = -60;
    s_pib.panId = 0xFFFF;
    s_pib.shortAddr = 0xFFFF;
    for (i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
        s_pib.extAddr[i] = 0;
    }
    s_pib.promiscuous = false;
    s_pib.rxOnWhenIdle = false;
    s_pending.enabled = false;
    s_pending.shortUsed = 0;
    s_pending.extUsed = 0;

    s_rngState = 0x2545F491;
    if (cfg->eui64) {
        for (i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
            s_rngState = (s_rngState << 5) ^ (s_rngState >> 27) ^ cfg->eui64[i];
        }
    }

    whal_Reg32_Write(base, EVENT_EN_REG, EVT_ALL & ~EVT_TIMER0);
    whal_Reg32_Write(base, TX_ABORT_EN_REG,
                     ABORT_BIT(TX_ABORT_RX_ACK_TIMEOUT) |
                     ABORT_BIT(TX_ABORT_TX_COEX_BREAK) |
                     ABORT_BIT(TX_ABORT_TX_SECURITY_ERROR) |
                     ABORT_BIT(TX_ABORT_CCA_FAILED) |
                     ABORT_BIT(TX_ABORT_CCA_BUSY));
    whal_Reg32_Write(base, RX_ABORT_EN_REG,
                     ABORT_BIT(RX_ABORT_TX_ACK_TIMEOUT) |
                     ABORT_BIT(RX_ABORT_TX_ACK_COEX_BREAK));
    whal_Reg32_Update(base, ED_CFG_REG, ED_PWR_SEL_AVG_Msk,
                      ED_PWR_SEL_AVG_Msk);
    whal_Reg32_Write(base, COEX_PTI_REG, COEX_PTI_DISABLED);
    whal_Reg32_Update(base, SEC_CTRL_REG, SEC_EN_Msk, 0);
    ieee802154_txon_delay_set();

    Esp32c6_Ieee802154_Stop(base);
    Esp32c6_Ieee802154_ApplyPib(base);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_Deinit(whal_Ieee802154 *radioDev)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    size_t irq;
    (void)radioDev;

    irq = Esp32c6_Ieee802154_IrqSave();
    Esp32c6_Ieee802154_Stop(base);
    whal_Reg32_Write(base, EVENT_EN_REG, 0);
    s_state = STATE_OFF;
    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_GetCaps(whal_Ieee802154 *radioDev,
                                           uint32_t *caps)
{
    (void)radioDev;

    if (!caps) {
        return WHAL_EINVAL;
    }

    *caps = WHAL_IEEE802154_CAP_AUTO_ACK | WHAL_IEEE802154_CAP_ACK_WAIT |
            WHAL_IEEE802154_CAP_CSMA_CA | WHAL_IEEE802154_CAP_RETRANSMIT |
            WHAL_IEEE802154_CAP_FRAME_FILTER |
            WHAL_IEEE802154_CAP_PROMISCUOUS |
            WHAL_IEEE802154_CAP_PENDING_TABLE |
            WHAL_IEEE802154_CAP_ENERGY_DETECT | WHAL_IEEE802154_CAP_CCA;

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_SetAttr(whal_Ieee802154 *radioDev,
                                           whal_Ieee802154_Attr attr,
                                           const whal_Ieee802154_AttrVal *val)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    bool rxAttr = true;
    size_t irq;
    size_t i;
    (void)radioDev;

    if (!val || attr == WHAL_IEEE802154_ATTR_EUI64 ||
        attr == WHAL_IEEE802154_ATTR_RX_SENSITIVITY) {
        return WHAL_EINVAL;
    }

    if ((attr == WHAL_IEEE802154_ATTR_CHANNEL &&
         (val->u8 < CHANNEL_MIN || val->u8 > CHANNEL_MAX)) ||
        (attr == WHAL_IEEE802154_ATTR_TX_POWER &&
         (val->i8 < TX_POWER_DBM_MIN || val->i8 > TX_POWER_DBM_MAX)) ||
        (attr == WHAL_IEEE802154_ATTR_CCA_MODE &&
         (val->u8 < WHAL_IEEE802154_CCA_MODE_ED ||
          val->u8 > WHAL_IEEE802154_CCA_MODE_ED_OR_CARRIER)) ||
        attr > WHAL_IEEE802154_ATTR_RX_SENSITIVITY) {
        return WHAL_ENOTSUP;
    }

    irq = Esp32c6_Ieee802154_IrqSave();

    if (s_state == STATE_OFF) {
        Esp32c6_Ieee802154_IrqRestore(irq);
        return WHAL_ENOTREADY;
    }

    switch (attr) {
    case WHAL_IEEE802154_ATTR_CHANNEL:
        s_pib.channel = val->u8;
        break;
    case WHAL_IEEE802154_ATTR_TX_POWER:
        s_pib.txPower = val->i8;
        if (val->i8 < TX_POWER_DBM_MAX) {
            s_pib.txPower -= (val->i8 - TX_POWER_DBM_MIN) % TX_POWER_DBM_STEP;
        }
        rxAttr = false;
        break;
    case WHAL_IEEE802154_ATTR_CCA_MODE:
        s_pib.ccaMode = val->u8;
        rxAttr = false;
        break;
    case WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD:
        s_pib.ccaThreshold = val->i8;
        rxAttr = false;
        break;
    case WHAL_IEEE802154_ATTR_PAN_ID:
        s_pib.panId = val->u16;
        break;
    case WHAL_IEEE802154_ATTR_SHORT_ADDR:
        s_pib.shortAddr = val->u16;
        break;
    case WHAL_IEEE802154_ATTR_EXT_ADDR:
        for (i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
            s_pib.extAddr[i] = val->bytes[i];
        }
        break;
    case WHAL_IEEE802154_ATTR_PROMISCUOUS:
        s_pib.promiscuous = val->u8 != 0;
        break;
    case WHAL_IEEE802154_ATTR_RX_ON_WHEN_IDLE:
        s_pib.rxOnWhenIdle = val->u8 != 0;
        break;
    default:
        break;
    }

    if (s_state == STATE_RX && rxAttr &&
        !(whal_Reg32_Read(base, EVENT_STATUS_REG) & EVT_RX_DONE)) {
        Esp32c6_Ieee802154_Cmd(base, CMD_STOP);
        if (!(whal_Reg32_Read(base, EVENT_STATUS_REG) & EVT_RX_DONE) ||
            Esp32c6_Ieee802154_RxSendsAck(base)) {
            s_state = STATE_IDLE;
        }
    }

    if (s_state == STATE_IDLE) {
        Esp32c6_Ieee802154_Stop(base);
        Esp32c6_Ieee802154_Idle(base);
    }

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_GetAttr(whal_Ieee802154 *radioDev,
                                           whal_Ieee802154_Attr attr,
                                           whal_Ieee802154_AttrVal *val)
{
    const whal_Esp32c6_Ieee802154_Cfg *cfg =
        (const whal_Esp32c6_Ieee802154_Cfg *)whal_Esp32c6_Ieee802154_Dev.cfg;
    size_t i;
    (void)radioDev;

    if (!val) {
        return WHAL_EINVAL;
    }

    switch (attr) {
    case WHAL_IEEE802154_ATTR_CHANNEL:
        val->u8 = s_pib.channel;
        break;
    case WHAL_IEEE802154_ATTR_TX_POWER:
        val->i8 = s_pib.txPower;
        break;
    case WHAL_IEEE802154_ATTR_CCA_MODE:
        val->u8 = s_pib.ccaMode;
        break;
    case WHAL_IEEE802154_ATTR_CCA_ED_THRESHOLD:
        val->i8 = s_pib.ccaThreshold;
        break;
    case WHAL_IEEE802154_ATTR_PAN_ID:
        val->u16 = s_pib.panId;
        break;
    case WHAL_IEEE802154_ATTR_SHORT_ADDR:
        val->u16 = s_pib.shortAddr;
        break;
    case WHAL_IEEE802154_ATTR_EXT_ADDR:
        for (i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
            val->bytes[i] = s_pib.extAddr[i];
        }
        break;
    case WHAL_IEEE802154_ATTR_PROMISCUOUS:
        val->u8 = s_pib.promiscuous;
        break;
    case WHAL_IEEE802154_ATTR_RX_ON_WHEN_IDLE:
        val->u8 = s_pib.rxOnWhenIdle;
        break;
    case WHAL_IEEE802154_ATTR_EUI64:
        if (!cfg->eui64) {
            return WHAL_ENOTSUP;
        }
        for (i = 0; i < WHAL_IEEE802154_EXT_ADDR_SZ; i++) {
            val->bytes[i] = cfg->eui64[i];
        }
        break;
    case WHAL_IEEE802154_ATTR_RX_SENSITIVITY:
        val->i8 = RX_SENSITIVITY_DBM;
        break;
    default:
        return WHAL_ENOTSUP;
    }

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_Transmit(whal_Ieee802154 *radioDev,
                                            const uint8_t *frame, size_t len,
                                            const whal_Ieee802154_TxCfg *txCfg)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    size_t irq;
    size_t i;
    (void)radioDev;

    if (!frame || !txCfg || len == 0 || len > WHAL_IEEE802154_FRAME_MAX) {
        return WHAL_EINVAL;
    }

    if (txCfg->csmaCa &&
        (txCfg->maxCsmaBackoffs > 5 || txCfg->maxBe < 3 || txCfg->maxBe > 8 ||
         txCfg->minBe > txCfg->maxBe)) {
        return WHAL_ENOTSUP;
    }
    if (txCfg->maxFrameRetries > 7) {
        return WHAL_ENOTSUP;
    }

    irq = Esp32c6_Ieee802154_IrqSave();

    if ((s_state != STATE_IDLE && s_state != STATE_RX) ||
        Esp32c6_Ieee802154_RxBusy(base)) {
        Esp32c6_Ieee802154_IrqRestore(irq);
        return WHAL_ENOTREADY;
    }

    Esp32c6_Ieee802154_Stop(base);
    Esp32c6_Ieee802154_ApplyPib(base);

    s_txBuf[0] = (uint8_t)(len + 2);
    for (i = 0; i < len; i++) {
        s_txBuf[1 + i] = frame[i];
    }

    s_tx.cfg = *txCfg;
    s_tx.ackRequested =
        (frame[0] & FCF_FRAME_TYPE_Msk) <= FCF_FRAME_TYPE_COMMAND &&
        (frame[0] & FCF_ACK_REQUEST_Msk);
    s_tx.nb = 0;
    s_tx.be = txCfg->minBe;
    s_tx.retries = 0;

    Esp32c6_Ieee802154_TxAttempt(base);

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_GetRssi(whal_Ieee802154 *radioDev,
                                           int8_t *rssi)
{
    (void)radioDev;

    if (!rssi) {
        return WHAL_EINVAL;
    }

    if (s_state == STATE_OFF) {
        return WHAL_ENOTREADY;
    }

    *rssi = (int8_t)(bt_bb_get_cur_rx_info() & 0xFF);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_Cca(whal_Ieee802154 *radioDev)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    size_t irq;
    (void)radioDev;

    irq = Esp32c6_Ieee802154_IrqSave();

    if ((s_state != STATE_IDLE && s_state != STATE_RX) ||
        Esp32c6_Ieee802154_RxBusy(base)) {
        Esp32c6_Ieee802154_IrqRestore(irq);
        return WHAL_ENOTREADY;
    }

    Esp32c6_Ieee802154_Stop(base);
    Esp32c6_Ieee802154_ApplyPib(base);
    whal_Reg32_Update(base, ED_DURATION_REG, ED_DURATION_Msk, CCA_SYMBOLS);
    Esp32c6_Ieee802154_Cmd(base, CMD_ED_START);
    s_state = STATE_CCA;

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_EnergyDetect(whal_Ieee802154 *radioDev,
                                                uint32_t durationUs)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    uint32_t symbols = durationUs / SYMBOL_US;
    size_t irq;
    (void)radioDev;

    if (symbols == 0) {
        return WHAL_ENOTSUP;
    }

    irq = Esp32c6_Ieee802154_IrqSave();

    if ((s_state != STATE_IDLE && s_state != STATE_RX) ||
        Esp32c6_Ieee802154_RxBusy(base)) {
        Esp32c6_Ieee802154_IrqRestore(irq);
        return WHAL_ENOTREADY;
    }

    Esp32c6_Ieee802154_Stop(base);
    Esp32c6_Ieee802154_ApplyPib(base);
    s_ed.symbolsLeft = symbols;
    s_ed.maxRss = INT8_MIN;
    Esp32c6_Ieee802154_EdStep(base);

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableEnable(whal_Ieee802154 *radioDev,
                                                      bool enable)
{
    (void)radioDev;

    s_pending.enabled = enable;

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableAddShort(whal_Ieee802154 *radioDev,
                                                        uint16_t addr)
{
    size_t irq;
    size_t i;
    size_t freeSlot = PENDING_TABLE_SZ;
    whal_Error err = WHAL_SUCCESS;
    (void)radioDev;

    irq = Esp32c6_Ieee802154_IrqSave();

    for (i = 0; i < PENDING_TABLE_SZ; i++) {
        if (!(s_pending.shortUsed & (1UL << i))) {
            if (freeSlot == PENDING_TABLE_SZ) {
                freeSlot = i;
            }
        } else if (s_pending.shortAddr[i] == addr) {
            break;
        }
    }

    if (i == PENDING_TABLE_SZ) {
        if (freeSlot == PENDING_TABLE_SZ) {
            err = WHAL_ENOTREADY;
        } else {
            s_pending.shortAddr[freeSlot] = addr;
            s_pending.shortUsed |= 1UL << freeSlot;
        }
    }

    Esp32c6_Ieee802154_IrqRestore(irq);

    return err;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableAddExtended(whal_Ieee802154 *radioDev,
                                                           const uint8_t *addr)
{
    size_t irq;
    size_t i;
    size_t j;
    size_t freeSlot = PENDING_TABLE_SZ;
    whal_Error err = WHAL_SUCCESS;
    (void)radioDev;

    if (!addr) {
        return WHAL_EINVAL;
    }

    irq = Esp32c6_Ieee802154_IrqSave();

    for (i = 0; i < PENDING_TABLE_SZ; i++) {
        if (!(s_pending.extUsed & (1UL << i))) {
            if (freeSlot == PENDING_TABLE_SZ) {
                freeSlot = i;
            }
            continue;
        }
        for (j = 0; j < WHAL_IEEE802154_EXT_ADDR_SZ; j++) {
            if (s_pending.extAddr[i][j] != addr[j]) {
                break;
            }
        }
        if (j == WHAL_IEEE802154_EXT_ADDR_SZ) {
            break;
        }
    }

    if (i == PENDING_TABLE_SZ) {
        if (freeSlot == PENDING_TABLE_SZ) {
            err = WHAL_ENOTREADY;
        } else {
            for (j = 0; j < WHAL_IEEE802154_EXT_ADDR_SZ; j++) {
                s_pending.extAddr[freeSlot][j] = addr[j];
            }
            s_pending.extUsed |= 1UL << freeSlot;
        }
    }

    Esp32c6_Ieee802154_IrqRestore(irq);

    return err;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableRemoveShort(whal_Ieee802154 *radioDev,
                                                           uint16_t addr)
{
    size_t irq;
    size_t i;
    (void)radioDev;

    irq = Esp32c6_Ieee802154_IrqSave();

    for (i = 0; i < PENDING_TABLE_SZ; i++) {
        if ((s_pending.shortUsed & (1UL << i)) &&
            s_pending.shortAddr[i] == addr) {
            s_pending.shortUsed &= ~(1UL << i);
        }
    }

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableRemoveExtended(whal_Ieee802154 *radioDev,
                                                              const uint8_t *addr)
{
    size_t irq;
    size_t i;
    size_t j;
    (void)radioDev;

    if (!addr) {
        return WHAL_EINVAL;
    }

    irq = Esp32c6_Ieee802154_IrqSave();

    for (i = 0; i < PENDING_TABLE_SZ; i++) {
        if (!(s_pending.extUsed & (1UL << i))) {
            continue;
        }
        for (j = 0; j < WHAL_IEEE802154_EXT_ADDR_SZ; j++) {
            if (s_pending.extAddr[i][j] != addr[j]) {
                break;
            }
        }
        if (j == WHAL_IEEE802154_EXT_ADDR_SZ) {
            s_pending.extUsed &= ~(1UL << i);
        }
    }

    Esp32c6_Ieee802154_IrqRestore(irq);

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_Ieee802154_PendingTableClear(whal_Ieee802154 *radioDev)
{
    (void)radioDev;

    s_pending.shortUsed = 0;
    s_pending.extUsed = 0;

    return WHAL_SUCCESS;
}

void whal_Esp32c6_Ieee802154_IrqHandler(whal_Ieee802154 *radioDev,
                                        const whal_Ieee802154_Callbacks *cb,
                                        void *ctx)
{
    uintptr_t base = whal_Esp32c6_Ieee802154_Dev.base;
    uint32_t events;
    uint32_t rxAbort;
    uint32_t txAbort;
    (void)radioDev;

    events = whal_Reg32_Read(base, EVENT_STATUS_REG) & EVT_ALL;
    rxAbort = whal_GetBits(RX_ABORT_Msk, RX_ABORT_Pos,
                           whal_Reg32_Read(base, RX_STATUS_REG));
    txAbort = whal_GetBits(TX_ABORT_Msk, TX_ABORT_Pos,
                           whal_Reg32_Read(base, TX_STATUS_REG));
    whal_Reg32_Write(base, EVENT_STATUS_REG, events);

    if ((events & EVT_TIMER1) && s_state == STATE_TX_BACKOFF) {
        whal_Reg32_Update(base, ED_DURATION_REG, ED_DURATION_Msk,
                          CCA_SYMBOLS);
        Esp32c6_Ieee802154_Cmd(base, CMD_CCA_TX_START);
        s_state = STATE_TX_CCA;
    }

    if ((events & EVT_TX_DONE) &&
        (s_state == STATE_TX || s_state == STATE_TX_CCA)) {
        if (s_tx.ackRequested) {
            whal_Reg32_Update(base, EVENT_EN_REG, EVT_TIMER0,
                              EVT_TIMER0);
            Esp32c6_Ieee802154_StartTimer(base, TIME0_THRESHOLD_REG,
                                          CMD_TIMER0_START,
                                          ACK_WAIT_LIMIT_US);
            s_state = STATE_RX_ACK;
        } else {
            if ((s_txBuf[1] & FCF_FRAME_TYPE_Msk) > FCF_FRAME_TYPE_COMMAND) {
                Esp32c6_Ieee802154_Cmd(base, CMD_STOP);
            }
            Esp32c6_Ieee802154_TxConfirm(base, WHAL_IEEE802154_TX_SUCCESS,
                                         NULL, 0, cb, ctx);
        }
    }

    if ((events & EVT_ACK_RX_DONE) && s_state == STATE_RX_ACK) {
        uint8_t phr = s_rxBuf[0] & 0x7F;

        Esp32c6_Ieee802154_Cmd(base, CMD_TIMER0_STOP);
        whal_Reg32_Update(base, EVENT_EN_REG, EVT_TIMER0, 0);
        Esp32c6_Ieee802154_TxConfirm(base, WHAL_IEEE802154_TX_SUCCESS,
                                     &s_rxBuf[1], phr >= 2 ? phr - 2 : 0,
                                     cb, ctx);
    }

    if ((events & EVT_RX_DONE) && s_state == STATE_RX) {
        const uint8_t *frame = &s_rxBuf[1];
        uint8_t phr = s_rxBuf[0] & 0x7F;

        if (phr >= 4 &&
            (frame[0] & FCF_FRAME_TYPE_Msk) > FCF_FRAME_TYPE_COMMAND) {
            Esp32c6_Ieee802154_Cmd(base, CMD_STOP);
            Esp32c6_Ieee802154_RxDeliver(base, cb, ctx, false);
        } else if (Esp32c6_Ieee802154_RxSendsAck(base)) {
            whal_Reg32_Update(base, ACK_PENDING_REG, ACK_PENDING_Msk,
                              Esp32c6_Ieee802154_PendingLookup(frame, phr - 2) ?
                              ACK_PENDING_Msk : 0);
            s_state = STATE_TX_ACK;
        } else {
            Esp32c6_Ieee802154_RxDeliver(base, cb, ctx, false);
        }
    }

    if ((events & EVT_ACK_TX_DONE) && s_state == STATE_TX_ACK) {
        Esp32c6_Ieee802154_RxDeliver(base, cb, ctx,
                                     whal_Reg32_Read(base, ACK_PENDING_REG) &
                                     ACK_PENDING_Msk);
    }

    if (events & EVT_RX_ABORT) {
        if (s_state == STATE_TX_ACK &&
            (rxAbort == RX_ABORT_TX_ACK_TIMEOUT ||
             rxAbort == RX_ABORT_TX_ACK_COEX_BREAK)) {
            Esp32c6_Ieee802154_RxDeliver(base, cb, ctx, false);
        } else if (s_state == STATE_RX) {
            Esp32c6_Ieee802154_StartRx(base);
        }
    }

    if (events & EVT_TX_ABORT) {
        if (s_state == STATE_TX_CCA &&
            (txAbort == TX_ABORT_CCA_BUSY ||
             txAbort == TX_ABORT_CCA_FAILED)) {
            Esp32c6_Ieee802154_TxChannelBusy(base, cb, ctx);
        } else if (s_state == STATE_RX_ACK &&
                   ((txAbort >= TX_ABORT_RX_ACK_SFD_TIMEOUT &&
                     txAbort <= TX_ABORT_RX_ACK_RESTART) ||
                    txAbort == TX_ABORT_RX_ACK_TIMEOUT)) {
            Esp32c6_Ieee802154_TxNoAck(base, cb, ctx);
        } else if ((s_state == STATE_TX || s_state == STATE_TX_CCA) &&
                   (txAbort == TX_ABORT_TX_COEX_BREAK ||
                    txAbort == TX_ABORT_TX_SECURITY_ERROR)) {
            Esp32c6_Ieee802154_TxConfirm(base,
                                         WHAL_IEEE802154_TX_CHANNEL_ACCESS_FAILURE,
                                         NULL, 0, cb, ctx);
        }
    }

    if ((events & EVT_TIMER0) && s_state == STATE_RX_ACK) {
        Esp32c6_Ieee802154_Cmd(base, CMD_STOP);
        Esp32c6_Ieee802154_TxNoAck(base, cb, ctx);
    }

    if ((events & EVT_ED_DONE) && s_state == STATE_ED) {
        int8_t rss = (int8_t)whal_GetBits(ED_RSS_Msk, ED_RSS_Pos,
                                          whal_Reg32_Read(base, ED_CFG_REG));

        if (rss > s_ed.maxRss) {
            s_ed.maxRss = rss;
        }

        if (s_ed.symbolsLeft > 0) {
            Esp32c6_Ieee802154_EdStep(base);
        } else {
            s_state = STATE_IDLE;
            if (cb && cb->EdConfirm) {
                cb->EdConfirm(ctx, s_ed.maxRss);
            }
            Esp32c6_Ieee802154_Resume(base);
        }
    } else if ((events & EVT_ED_DONE) && s_state == STATE_CCA) {
        bool busy = whal_Reg32_Read(base, ED_CFG_REG) & CCA_BUSY_Msk;

        s_state = STATE_IDLE;
        if (cb && cb->CcaConfirm) {
            cb->CcaConfirm(ctx, busy);
        }
        Esp32c6_Ieee802154_Resume(base);
    }
}

#ifndef WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING
const whal_Ieee802154Driver whal_Esp32c6_Ieee802154_Driver = {
    .Init = whal_Esp32c6_Ieee802154_Init,
    .Deinit = whal_Esp32c6_Ieee802154_Deinit,
    .GetCaps = whal_Esp32c6_Ieee802154_GetCaps,
    .SetAttr = whal_Esp32c6_Ieee802154_SetAttr,
    .GetAttr = whal_Esp32c6_Ieee802154_GetAttr,
    .Transmit = whal_Esp32c6_Ieee802154_Transmit,
    .GetRssi = whal_Esp32c6_Ieee802154_GetRssi,
    .Cca = whal_Esp32c6_Ieee802154_Cca,
    .EnergyDetect = whal_Esp32c6_Ieee802154_EnergyDetect,
    .PendingTableEnable = whal_Esp32c6_Ieee802154_PendingTableEnable,
    .PendingTableAddShort = whal_Esp32c6_Ieee802154_PendingTableAddShort,
    .PendingTableAddExtended = whal_Esp32c6_Ieee802154_PendingTableAddExtended,
    .PendingTableRemoveShort = whal_Esp32c6_Ieee802154_PendingTableRemoveShort,
    .PendingTableRemoveExtended = whal_Esp32c6_Ieee802154_PendingTableRemoveExtended,
    .PendingTableClear = whal_Esp32c6_Ieee802154_PendingTableClear,
};
#endif /* !WHAL_CFG_ESP32C6_IEEE802154_DIRECT_API_MAPPING */
