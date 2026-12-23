/* ts50x_rot.c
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
#include <wolfHAL/rot/ts50x_rot.h>
#include <wolfHAL/i2c/i2c.h>
#include <wolfHAL/timeout.h>
#include <wolfHAL/error.h>

/* TS50x runtime registers. Each is one byte; wider fields are little-endian
 * and read one register at a time, as the TS50x host tools do. */
#define TS50X_REG_FLASH_PRESENT     0x00
#define TS50X_REG_FLASH_AUTH        0x01
#define TS50X_REG_ISOLATION         0x02
#define TS50X_REG_BOOT_IMAGE        0x03
#define TS50X_REG_IMAGE_AUTH        0x04  /* 0x04-0x07 */
#define TS50X_REG_CMD_STATUS        0x08
#define TS50X_REG_EVENT_STATUS      0x09
#define TS50X_REG_APCFG_STATUS      0x0E
#define TS50X_REG_ISO_RELEASE       0x40
#define TS50X_REG_RESTORE           0x60
#define TS50X_REG_RESTORE_RESET     0x61
#define TS50X_REG_RESTORE_STATUS    0x64
#define TS50X_REG_LED               0x68
#define TS50X_REG_LED_STATUS        0x69
#define TS50X_REG_SERIAL            0x87
#define TS50X_REG_SERIAL_STATUS     0x88
#define TS50X_REG_SERIAL_DATA       0x89
#define TS50X_REG_FATAL             0x8A
#define TS50X_REG_REVISION          0x8B

/* Command registers: bit 0 starts the command. Status registers: bit 0 is
 * done (write 1 to clear), bit 1 is success. */
#define TS50X_CMD_START             0x01
#define TS50X_STS_DONE              0x01
#define TS50X_STS_OK                0x02

#define TS50X_RESTORE_IMAGE_Pos     3
#define TS50X_LED0_OFF              0x02
#define TS50X_LED1_OFF              0x04
#define TS50X_FATAL_RELEASED        0x02

static int Ts50x_CfgValid(const whal_Ts50x_Cfg *cfg)
{
    return cfg && cfg->i2c && cfg->comCfg;
}

static whal_Error Ts50x_Read(whal_Ts50x_Cfg *cfg, uint8_t reg, uint8_t *val)
{
    return whal_I2c_ReadReg(cfg->i2c, reg, val, 1);
}

static whal_Error Ts50x_Write(whal_Ts50x_Cfg *cfg, uint8_t reg, uint8_t val)
{
    return whal_I2c_WriteReg(cfg->i2c, reg, &val, 1);
}

/* A private copy, so a bus driver sharing cfg->timeout cannot restart it */
static whal_Timeout *Ts50x_StartTimeout(whal_Ts50x_Cfg *cfg,
                                        whal_Timeout *local)
{
    if (!cfg->timeout)
        return NULL;
    *local = *cfg->timeout;
    WHAL_TIMEOUT_START(local);
    return local;
}

/* Poll a command status register until done, then clear done */
static whal_Error Ts50x_WaitDone(whal_Ts50x_Cfg *cfg, uint8_t reg,
                                 uint8_t *status)
{
    whal_Timeout local;
    whal_Timeout *t;
    whal_Error err;
    uint8_t sts;

    t = Ts50x_StartTimeout(cfg, &local);
    (void)t;  /* Unused with WHAL_CFG_NO_TIMEOUT */
    while (1) {
        err = Ts50x_Read(cfg, reg, &sts);
        if (err)
            return err;
        if (sts & TS50X_STS_DONE)
            break;
        if (WHAL_TIMEOUT_EXPIRED(t))
            return WHAL_ETIMEOUT;
        if (cfg->DelayMs)
            cfg->DelayMs(cfg->pollMs);
    }

    if (status)
        *status = sts;
    return Ts50x_Write(cfg, reg, TS50X_STS_DONE);
}

static whal_Error Ts50x_EndCom(whal_Ts50x_Cfg *cfg, whal_Error err)
{
    whal_Error endErr = whal_I2c_EndCom(cfg->i2c);

    if (endErr && !err)
        err = endErr;
    return err;
}

whal_Error whal_Ts50x_Init(whal_Ts50x_Cfg *cfg)
{
    uint8_t rev;

    return whal_Ts50x_GetRevision(cfg, &rev);
}

whal_Error whal_Ts50x_Deinit(whal_Ts50x_Cfg *cfg)
{
    if (!Ts50x_CfgValid(cfg))
        return WHAL_EINVAL;
    return WHAL_SUCCESS;
}

whal_Error whal_Ts50x_GetId(whal_Ts50x_Cfg *cfg, void *id, size_t *idSz)
{
    uint8_t *out = (uint8_t *)id;
    whal_Error err;
    uint8_t sts = 0;
    size_t i;

    if (!Ts50x_CfgValid(cfg) || !id || !idSz || *idSz < WHAL_TS50X_ID_SZ)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    /* Clear a done left by an earlier command before starting */
    err = Ts50x_Write(cfg, TS50X_REG_SERIAL_STATUS, TS50X_STS_DONE);
    if (!err)
        err = Ts50x_Write(cfg, TS50X_REG_SERIAL, TS50X_CMD_START);
    if (err)
        goto cleanup;
    err = Ts50x_WaitDone(cfg, TS50X_REG_SERIAL_STATUS, &sts);
    if (err)
        goto cleanup;
    if (!(sts & TS50X_STS_OK)) {
        err = WHAL_EHARDWARE;
        goto cleanup;
    }

    /* The data register returns the next serial number byte on each read */
    for (i = 0; i < WHAL_TS50X_ID_SZ; i++) {
        err = Ts50x_Read(cfg, TS50X_REG_SERIAL_DATA, &out[i]);
        if (err)
            goto cleanup;
    }
    *idSz = WHAL_TS50X_ID_SZ;

cleanup:
    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_GetStatus(whal_Ts50x_Cfg *cfg, whal_Ts50x_Status *s)
{
    whal_Error err;
    uint8_t b;
    size_t i;

    if (!Ts50x_CfgValid(cfg) || !s)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    err = Ts50x_Read(cfg, TS50X_REG_FLASH_PRESENT, &s->flashPresent);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_FLASH_AUTH, &s->flashAuth);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_ISOLATION, &s->isolation);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_BOOT_IMAGE, &s->bootImage);
    s->imageAuth = 0;
    for (i = 0; !err && i < 4; i++) {
        err = Ts50x_Read(cfg, TS50X_REG_IMAGE_AUTH + i, &b);
        if (!err)
            s->imageAuth |= (uint32_t)b << (8 * i);
    }
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_CMD_STATUS, &s->cmdStatus);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_EVENT_STATUS, &s->eventStatus);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_APCFG_STATUS, &s->apCfgStatus);

    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_ReleaseFlash(whal_Ts50x_Cfg *cfg, size_t component)
{
    whal_Timeout local;
    whal_Timeout *t;
    whal_Error err;
    uint8_t iso;

    if (!Ts50x_CfgValid(cfg) || component > WHAL_TS50X_COMPONENT_1)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    err = Ts50x_Write(cfg, TS50X_REG_ISO_RELEASE, (uint8_t)(1u << component));
    if (err)
        goto cleanup;

    /* There is no done bit; wait for the isolation bit to clear */
    t = Ts50x_StartTimeout(cfg, &local);
    (void)t;  /* Unused with WHAL_CFG_NO_TIMEOUT */
    while (1) {
        err = Ts50x_Read(cfg, TS50X_REG_ISOLATION, &iso);
        if (err || !((iso >> component) & 1))
            break;
        if (WHAL_TIMEOUT_EXPIRED(t)) {
            err = WHAL_ETIMEOUT;
            break;
        }
        if (cfg->DelayMs)
            cfg->DelayMs(cfg->pollMs);
    }

cleanup:
    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_GetRevision(whal_Ts50x_Cfg *cfg, uint8_t *rev)
{
    whal_Error err;

    if (!Ts50x_CfgValid(cfg) || !rev)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;
    err = Ts50x_Read(cfg, TS50X_REG_REVISION, rev);
    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_RestoreImage(whal_Ts50x_Cfg *cfg, uint8_t image,
                                  int resetAp, uint8_t *status)
{
    whal_Error err;
    uint8_t sts = 0;

    if (!Ts50x_CfgValid(cfg) || image > WHAL_TS50X_IMAGE_MAX)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    err = Ts50x_Write(cfg, TS50X_REG_RESTORE_STATUS, TS50X_STS_DONE);
    if (!err)
        err = Ts50x_Write(cfg, TS50X_REG_RESTORE_RESET, resetAp ? 1 : 0);
    if (!err)
        err = Ts50x_Write(cfg, TS50X_REG_RESTORE, (uint8_t)(TS50X_CMD_START |
            (image << TS50X_RESTORE_IMAGE_Pos)));
    if (!err)
        err = Ts50x_WaitDone(cfg, TS50X_REG_RESTORE_STATUS, &sts);
    if (!err && !(sts & TS50X_STS_OK))
        err = WHAL_EHARDWARE;
    if (status)
        *status = sts;

    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_ToggleFatal(whal_Ts50x_Cfg *cfg, uint8_t *released)
{
    whal_Error err;
    uint8_t val = 0;

    if (!Ts50x_CfgValid(cfg) || !released)
        return WHAL_EINVAL;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    err = Ts50x_Write(cfg, TS50X_REG_FATAL, TS50X_CMD_START);
    if (!err)
        err = Ts50x_Read(cfg, TS50X_REG_FATAL, &val);
    if (!err)
        *released = (val & TS50X_FATAL_RELEASED) ? 1 : 0;

    return Ts50x_EndCom(cfg, err);
}

whal_Error whal_Ts50x_LedsOff(whal_Ts50x_Cfg *cfg, int led0, int led1)
{
    whal_Error err;
    uint8_t cmd = TS50X_CMD_START;
    uint8_t sts = 0;

    if (!Ts50x_CfgValid(cfg))
        return WHAL_EINVAL;
    if (led0)
        cmd |= TS50X_LED0_OFF;
    if (led1)
        cmd |= TS50X_LED1_OFF;

    err = whal_I2c_StartCom(cfg->i2c, cfg->comCfg);
    if (err)
        return err;

    err = Ts50x_Write(cfg, TS50X_REG_LED_STATUS, TS50X_STS_DONE);
    if (!err)
        err = Ts50x_Write(cfg, TS50X_REG_LED, cmd);
    if (!err)
        err = Ts50x_WaitDone(cfg, TS50X_REG_LED_STATUS, &sts);
    if (!err && !(sts & TS50X_STS_OK))
        err = WHAL_EHARDWARE;

    return Ts50x_EndCom(cfg, err);
}
