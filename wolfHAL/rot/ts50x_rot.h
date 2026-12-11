/* ts50x_rot.h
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

#ifndef WHAL_TS50X_ROT_H
#define WHAL_TS50X_ROT_H

#include <stdint.h>
#include <stddef.h>
#include <wolfHAL/i2c/i2c.h>
#include <wolfHAL/timeout.h>

/*
 * @file ts50x_rot.h
 * @brief Microchip TS50x (TS500 TrustFLEX) platform root of trust driver.
 *
 * Runtime host interface over the TS50x I2C target port. The register map
 * follows the TS50x 1.0.0 host tools and is provisional until it is checked
 * against the TS50x I2C command specification. Only commands that do not
 * change OTP state are provided: no key revocation, rollback commit,
 * provisioning or crisis recovery.
 */

/* Factory default runtime I2C address. The address a board uses is set by
 * its APCFG table and the I2C address strap. */
#define WHAL_TS50X_I2C_ADDR       0x12

/* Size of the identity GetId returns (a hashed serial number) */
#define WHAL_TS50X_ID_SZ          48

/* Flash components the TS50x isolates */
#define WHAL_TS50X_COMPONENT_0    0
#define WHAL_TS50X_COMPONENT_1    1

/* Highest APCFG image map index RestoreImage accepts */
#define WHAL_TS50X_IMAGE_MAX      15

/* Status bits, per component (bit 0 = component 0, bit 1 = component 1) */
#define WHAL_TS50X_FLASH_PRESENT(s, c)   (((s)->flashPresent >> (c)) & 1)
#define WHAL_TS50X_FLASH_AUTH_OK(s, c)   (((s)->flashAuth >> (c)) & 1)
#define WHAL_TS50X_FLASH_ISOLATED(s, c)  (((s)->isolation >> (c)) & 1)
/* AP released from reset */
#define WHAL_TS50X_AP_RUNNING(s)         (((s)->isolation >> 2) & 1)

/*
 * @brief TS50x authentication status, read by GetStatus.
 */
typedef struct {
    uint8_t flashPresent;   /* Flash component presence, bit per component */
    uint8_t flashAuth;      /* Flash component authentication passed */
    uint8_t isolation;      /* Bits 0-1 component isolated, bit 2 AP running */
    uint8_t bootImage;      /* TS50x firmware image (TAG) status */
    uint32_t imageAuth;     /* AP image authentication status, 16 images */
    uint8_t cmdStatus;      /* Bit 0: an I2C command is in progress */
    uint8_t eventStatus;    /* Heartbeat LED monitoring events */
    uint8_t apCfgStatus;    /* Active and valid APCFG tables */
} whal_Ts50x_Status;

/*
 * @brief TS50x configuration.
 */
typedef struct {
    whal_I2c *i2c;               /* I2C bus the TS50x is connected to */
    whal_I2c_ComCfg *comCfg;     /* I2C session parameters (addr, freq) */
    whal_Timeout *timeout;       /* Bounds each command's completion poll */
    void (*DelayMs)(size_t ms);  /* Optional delay between polls */
    size_t pollMs;               /* Poll interval when DelayMs is set */
} whal_Ts50x_Cfg;

/*
 * @brief Check the TS50x responds and read its device revision.
 *
 * @param cfg TS50x configuration.
 *
 * @retval WHAL_SUCCESS On success.
 * @retval WHAL_EINVAL  Invalid configuration.
 */
whal_Error whal_Ts50x_Init(whal_Ts50x_Cfg *cfg);

/*
 * @brief Deinitialize the TS50x. The device itself is left running.
 *
 * @param cfg TS50x configuration.
 *
 * @retval WHAL_SUCCESS On success.
 */
whal_Error whal_Ts50x_Deinit(whal_Ts50x_Cfg *cfg);

/*
 * @brief Read the TS50x's 48-byte hashed serial number.
 *
 * @param cfg  TS50x configuration.
 * @param id   Buffer of at least WHAL_TS50X_ID_SZ bytes.
 * @param idSz In: size of id. Out: WHAL_TS50X_ID_SZ.
 *
 * @retval WHAL_SUCCESS   On success.
 * @retval WHAL_EINVAL    id is too small.
 * @retval WHAL_ETIMEOUT  The command did not complete.
 * @retval WHAL_EHARDWARE The TS50x reported a failure.
 */
whal_Error whal_Ts50x_GetId(whal_Ts50x_Cfg *cfg, void *id, size_t *idSz);

/*
 * @brief Read the authentication status registers.
 *
 * @param cfg    TS50x configuration.
 * @param status Pointer to a whal_Ts50x_Status.
 *
 * @retval WHAL_SUCCESS On success.
 */
whal_Error whal_Ts50x_GetStatus(whal_Ts50x_Cfg *cfg,
                                whal_Ts50x_Status *status);

/*
 * @brief Release a flash component from isolation, so the host can write it.
 *
 * @param cfg       TS50x configuration.
 * @param component WHAL_TS50X_COMPONENT_0 or WHAL_TS50X_COMPONENT_1.
 *
 * @retval WHAL_SUCCESS  The component is no longer isolated.
 * @retval WHAL_EINVAL   Component out of range.
 * @retval WHAL_ETIMEOUT The component is still isolated.
 */
whal_Error whal_Ts50x_ReleaseFlash(whal_Ts50x_Cfg *cfg, size_t component);
/*
 * @brief Read the TS50x device revision (0 = A, 1 = B, ...).
 *
 * @param cfg TS50x configuration.
 * @param rev Receives the revision.
 *
 * @retval WHAL_SUCCESS On success.
 * @retval WHAL_EINVAL  Null pointer.
 */
whal_Error whal_Ts50x_GetRevision(whal_Ts50x_Cfg *cfg, uint8_t *rev);

/*
 * @brief Restore an AP firmware image from its recovery copy.
 *
 * @param cfg     TS50x configuration.
 * @param image   APCFG image map index, 0 to WHAL_TS50X_IMAGE_MAX.
 * @param resetAp Nonzero to hold the AP in reset during the restore.
 * @param status  Optional, receives the raw command status byte.
 *
 * @retval WHAL_SUCCESS   The image was restored.
 * @retval WHAL_EINVAL    Image index out of range.
 * @retval WHAL_ETIMEOUT  The command did not complete.
 * @retval WHAL_EHARDWARE The TS50x reported a failure; see status.
 */
whal_Error whal_Ts50x_RestoreImage(whal_Ts50x_Cfg *cfg, uint8_t image,
                                  int resetAp, uint8_t *status);

/*
 * @brief Toggle the FATAL_ERROR# output and read back its level.
 *
 * @param cfg      TS50x configuration.
 * @param released Receives 1 when FATAL_ERROR# is high (deasserted).
 *
 * @retval WHAL_SUCCESS On success.
 * @retval WHAL_EINVAL  Null pointer.
 */
whal_Error whal_Ts50x_ToggleFatal(whal_Ts50x_Cfg *cfg, uint8_t *released);

/*
 * @brief Turn off TS50x status LEDs. The command cannot turn an LED on.
 *
 * @param cfg  TS50x configuration.
 * @param led0 Nonzero to turn LED0 off, zero to leave it unchanged.
 * @param led1 Nonzero to turn LED1 off, zero to leave it unchanged.
 *
 * @retval WHAL_SUCCESS   On success.
 * @retval WHAL_EHARDWARE The device reported the command failed.
 * @retval WHAL_ETIMEOUT  The command did not complete.
 */
whal_Error whal_Ts50x_LedsOff(whal_Ts50x_Cfg *cfg, int led0, int led1);

#endif /* WHAL_TS50X_ROT_H */
