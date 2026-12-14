/* can.h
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

#ifndef WHAL_CAN_H
#define WHAL_CAN_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/error.h>

/**
 * @file can.h
 * @brief Generic CAN abstraction and driver interface.
 *
 * Covers classic CAN and CAN FD. Bit timing, operating mode, acceptance
 * filters and any controller memory layout are one-time setup held in the
 * driver config and applied by Init. Frames are exchanged one at a time with
 * Send and Recv. GetState reports the error confinement state and Recover
 * restarts the controller after bus-off; recovery is never automatic.
 */

/** Largest payload a whal_Can_Frame can hold. */
#ifdef WHAL_CFG_CAN_FD
#define WHAL_CAN_MAX_DATA_LEN  64
#else
#define WHAL_CAN_MAX_DATA_LEN  8
#endif

/** Largest payload of a classic CAN frame. */
#define WHAL_CAN_CLASSIC_MAX_DATA_LEN  8

/** Largest standard (11-bit) identifier. */
#define WHAL_CAN_STD_ID_MAX  0x7FFUL
/** Largest extended (29-bit) identifier. */
#define WHAL_CAN_EXT_ID_MAX  0x1FFFFFFFUL

/* Frame flags; values for whal_Can_Frame.flags. */
#define WHAL_CAN_FLAG_EXT  (1U << 0)  /* 29-bit extended identifier */
#define WHAL_CAN_FLAG_RTR  (1U << 1)  /* remote frame, classic CAN only */
#define WHAL_CAN_FLAG_FD   (1U << 2)  /* CAN FD frame */
#define WHAL_CAN_FLAG_BRS  (1U << 3)  /* FD bit rate switch */
#define WHAL_CAN_FLAG_ESI  (1U << 4)  /* FD error state indicator: sender is error passive */

/* Filter flags; values for whal_Can_Filter.flags. */
#define WHAL_CAN_FILTER_EXT  (1U << 0)  /* match extended identifiers */

/* Error confinement states reported by GetState. */
#define WHAL_CAN_STATE_ERROR_ACTIVE   0  /* both error counters below 96 */
#define WHAL_CAN_STATE_ERROR_WARNING  1  /* an error counter at 96 or above */
#define WHAL_CAN_STATE_ERROR_PASSIVE  2  /* an error counter at 128 or above */
#define WHAL_CAN_STATE_BUS_OFF        3  /* off the bus until Recover */

/**
 * @brief A single CAN or CAN FD frame.
 *
 * len is the payload length in bytes. Classic frames carry 0 to 8 bytes. FD
 * frames carry 0 to 8, 12, 16, 20, 24, 32, 48 or 64 bytes, limited by
 * WHAL_CAN_MAX_DATA_LEN.
 */
typedef struct {
    uint32_t id;
    uint8_t flags;
    uint8_t len;
    uint8_t data[WHAL_CAN_MAX_DATA_LEN];
} whal_Can_Frame;

/**
 * @brief An acceptance filter, used in driver configs.
 *
 * A frame matches when its identifier type equals the WHAL_CAN_FILTER_EXT
 * flag and (frame id & mask) == (id & mask).
 */
typedef struct {
    uint32_t id;
    uint32_t mask;
    uint8_t flags;
} whal_Can_Filter;

typedef struct whal_Can whal_Can;

/**
 * @brief Driver vtable for CAN devices.
 */
typedef struct {
    /* Configure the controller from its cfg and join the bus. */
    whal_Error (*Init)(whal_Can *canDev);
    /* Leave the bus and stop the controller. */
    whal_Error (*Deinit)(whal_Can *canDev);
    /* Queue a frame for transmission. */
    whal_Error (*Send)(whal_Can *canDev, const whal_Can_Frame *frame);
    /* Take the next received frame. */
    whal_Error (*Recv)(whal_Can *canDev, whal_Can_Frame *frame);
    /* Read the error confinement state and error counters. */
    whal_Error (*GetState)(whal_Can *canDev, uint8_t *state,
                           uint8_t *txErrCnt, uint8_t *rxErrCnt);
    /* Restart the controller after bus-off. */
    whal_Error (*Recover)(whal_Can *canDev);
} whal_CanDriver;

/**
 * @brief CAN device instance with a base address, driver vtable, and platform-specific cfg.
 */
struct whal_Can {
    const uintptr_t base;
    const whal_CanDriver *driver;
    void *cfg;
};

/**
 * @brief Payload length in bytes for a DLC code.
 *
 * @param dlc   DLC code, 0 to 15.
 * @param flags Frame flags; WHAL_CAN_FLAG_FD selects FD decoding.
 *
 * @return Payload length in bytes. DLC 9 to 15 map to the CAN FD lengths for
 *         FD frames with WHAL_CFG_CAN_FD, and to 8 otherwise.
 */
static inline uint8_t whal_Can_DlcToLen(uint8_t dlc, uint8_t flags)
{
#ifdef WHAL_CFG_CAN_FD
    static const uint8_t lens[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64
    };

    if (flags & WHAL_CAN_FLAG_FD)
        return lens[dlc & 0xF];
#else
    (void)flags;
#endif
    return (dlc > 8) ? 8 : dlc;
}

/**
 * @brief Smallest DLC code whose payload holds a given length.
 *
 * @param len Payload length in bytes.
 *
 * @return DLC code, 0 to 15. Lengths above 64 return 15.
 */
static inline uint8_t whal_Can_LenToDlc(uint8_t len)
{
    static const uint8_t dlcs[65] = {
        0, 1, 2, 3, 4, 5, 6, 7, 8,          /* 0 - 8 */
        9, 9, 9, 9,                         /* 9 - 12 */
        10, 10, 10, 10,                     /* 13 - 16 */
        11, 11, 11, 11,                     /* 17 - 20 */
        12, 12, 12, 12,                     /* 21 - 24 */
        13, 13, 13, 13, 13, 13, 13, 13,     /* 25 - 32 */
        14, 14, 14, 14, 14, 14, 14, 14,     /* 33 - 40 */
        14, 14, 14, 14, 14, 14, 14, 14,     /* 41 - 48 */
        15, 15, 15, 15, 15, 15, 15, 15,     /* 49 - 56 */
        15, 15, 15, 15, 15, 15, 15, 15      /* 57 - 64 */
    };

    if (len > 64)
        return 15;

    return dlcs[len];
}

/**
 * @brief Initializes a CAN device and joins the bus.
 *
 * Applies bit timing, mode, acceptance filters and any controller memory
 * layout from the driver config.
 *
 * @param canDev Pointer to the CAN instance to initialize.
 *
 * @retval WHAL_SUCCESS  Controller configured and on the bus.
 * @retval WHAL_EINVAL   Null pointer or invalid configuration.
 * @retval WHAL_ENOTSUP  Operation, or a requested mode, not supported by this driver.
 * @retval WHAL_ETIMEOUT The controller did not enter or leave init mode in time.
 */
whal_Error whal_Can_Init(whal_Can *canDev);

/**
 * @brief Removes a CAN device from the bus and stops the controller.
 *
 * @param canDev Pointer to the CAN instance to deinitialize.
 *
 * @retval WHAL_SUCCESS  Controller stopped.
 * @retval WHAL_EINVAL   Null pointer.
 * @retval WHAL_ENOTSUP  Operation not implemented by this driver.
 * @retval WHAL_ETIMEOUT The controller did not stop in time.
 */
whal_Error whal_Can_Deinit(whal_Can *canDev);

/**
 * @brief Queues a frame for transmission.
 *
 * Waits for a free transmit slot, bounded by the driver's timeout. Success
 * means the frame was queued, not that it reached the bus.
 *
 * @param canDev Pointer to the CAN instance.
 * @param frame  Frame to send.
 *
 * @retval WHAL_SUCCESS   Frame queued.
 * @retval WHAL_EINVAL    Null pointer, identifier out of range, or a length or
 *                        flag combination the frame format cannot encode.
 * @retval WHAL_ENOTSUP   Frame type (e.g. FD) not supported by this driver or
 *                        not enabled in its config.
 * @retval WHAL_EHARDWARE The controller is in bus-off.
 * @retval WHAL_ETIMEOUT  No transmit slot became free in time.
 */
whal_Error whal_Can_Send(whal_Can *canDev, const whal_Can_Frame *frame);

/**
 * @brief Takes the next received frame.
 *
 * Does not wait. Callers poll until a frame is available.
 *
 * @param canDev Pointer to the CAN instance.
 * @param frame  Receives the frame.
 *
 * @retval WHAL_SUCCESS   Frame received.
 * @retval WHAL_EINVAL    Null pointer.
 * @retval WHAL_ENOTSUP   Operation not implemented by this driver.
 * @retval WHAL_ENOTREADY No frame available.
 */
whal_Error whal_Can_Recv(whal_Can *canDev, whal_Can_Frame *frame);

/**
 * @brief Reads the error confinement state and error counters.
 *
 * Any output pointer may be NULL.
 *
 * @param canDev   Pointer to the CAN instance.
 * @param state    Receives a WHAL_CAN_STATE_* value.
 * @param txErrCnt Receives the transmit error counter.
 * @param rxErrCnt Receives the receive error counter.
 *
 * @retval WHAL_SUCCESS  State read.
 * @retval WHAL_EINVAL   Null device pointer.
 * @retval WHAL_ENOTSUP  Operation not implemented by this driver.
 */
whal_Error whal_Can_GetState(whal_Can *canDev, uint8_t *state,
                             uint8_t *txErrCnt, uint8_t *rxErrCnt);

/**
 * @brief Restarts the controller after bus-off.
 *
 * Discards frames still queued for transmission, then waits, bounded by the
 * driver's timeout, for the controller to complete the bus-off recovery
 * sequence and return to error active. Does nothing if the controller is not
 * in bus-off.
 *
 * @param canDev Pointer to the CAN instance.
 *
 * @retval WHAL_SUCCESS  Controller is back on the bus.
 * @retval WHAL_EINVAL   Null pointer.
 * @retval WHAL_ENOTSUP  Operation not implemented by this driver.
 * @retval WHAL_ETIMEOUT Recovery did not complete in time.
 */
whal_Error whal_Can_Recover(whal_Can *canDev);

#endif /* WHAL_CAN_H */
