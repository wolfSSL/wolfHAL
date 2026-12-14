/* can.c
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
#include <wolfHAL/can/can.h>
#include <wolfHAL/error.h>

#define WHAL_CAN_FLAG_ALL (WHAL_CAN_FLAG_EXT | WHAL_CAN_FLAG_RTR | \
                           WHAL_CAN_FLAG_FD | WHAL_CAN_FLAG_BRS | \
                           WHAL_CAN_FLAG_ESI)

static whal_Error whal_Can_CheckFrame(const whal_Can_Frame *frame)
{
    if (frame->flags & ~WHAL_CAN_FLAG_ALL)
        return WHAL_EINVAL;

    if (frame->flags & WHAL_CAN_FLAG_EXT) {
        if (frame->id > WHAL_CAN_EXT_ID_MAX)
            return WHAL_EINVAL;
    }
    else if (frame->id > WHAL_CAN_STD_ID_MAX) {
        return WHAL_EINVAL;
    }

    if (frame->len > WHAL_CAN_MAX_DATA_LEN)
        return WHAL_EINVAL;

    if (frame->flags & WHAL_CAN_FLAG_FD) {
        if ((frame->flags & WHAL_CAN_FLAG_RTR) ||
            whal_Can_DlcToLen(whal_Can_LenToDlc(frame->len),
                              WHAL_CAN_FLAG_FD) != frame->len)
            return WHAL_EINVAL;
        return WHAL_SUCCESS;
    }

    if ((frame->flags & (WHAL_CAN_FLAG_BRS | WHAL_CAN_FLAG_ESI)) ||
        frame->len > WHAL_CAN_CLASSIC_MAX_DATA_LEN)
        return WHAL_EINVAL;

    return WHAL_SUCCESS;
}

inline whal_Error whal_Can_Init(whal_Can *canDev)
{
    if (!canDev)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->Init)
        return WHAL_ENOTSUP;

    return canDev->driver->Init(canDev);
}

inline whal_Error whal_Can_Deinit(whal_Can *canDev)
{
    if (!canDev)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->Deinit)
        return WHAL_ENOTSUP;

    return canDev->driver->Deinit(canDev);
}

inline whal_Error whal_Can_Send(whal_Can *canDev, const whal_Can_Frame *frame)
{
    if (!canDev || !frame || whal_Can_CheckFrame(frame) != WHAL_SUCCESS)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->Send)
        return WHAL_ENOTSUP;

    return canDev->driver->Send(canDev, frame);
}

inline whal_Error whal_Can_Recv(whal_Can *canDev, whal_Can_Frame *frame)
{
    if (!canDev || !frame)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->Recv)
        return WHAL_ENOTSUP;

    return canDev->driver->Recv(canDev, frame);
}

inline whal_Error whal_Can_GetState(whal_Can *canDev, uint8_t *state,
                                    uint8_t *txErrCnt, uint8_t *rxErrCnt)
{
    if (!canDev)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->GetState)
        return WHAL_ENOTSUP;

    return canDev->driver->GetState(canDev, state, txErrCnt, rxErrCnt);
}

inline whal_Error whal_Can_Recover(whal_Can *canDev)
{
    if (!canDev)
        return WHAL_EINVAL;
    if (!canDev->driver || !canDev->driver->Recover)
        return WHAL_ENOTSUP;

    return canDev->driver->Recover(canDev);
}
