/* test_ts50x_rot.c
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
#include <string.h>
#include <wolfHAL/wolfHAL.h>
#include <wolfHAL/rot/ts50x_rot.h>
#include "../../tests/test.h"

/*
 * A simulated TS50x register file behind a mock I2C bus. Command registers
 * complete after a set number of status polls, status registers clear done
 * on a write of 1, and every register write is logged so tests can check
 * the command sequence.
 */

#define SIM_LOG_MAX 32

static struct {
    uint8_t regs[256];
    uint8_t serial[WHAL_TS50X_ID_SZ];
    size_t serialIdx;
    int pollsLeft;          /* Status polls before a command completes */
    int neverDone;          /* Commands never complete */
    uint8_t result;         /* Status bits set on completion, besides done */
    int failTransfer;       /* Fail the Nth transfer (1-based), 0 = never */
    int transfers;
    int sessions;           /* StartCom minus EndCom */
    int restartTimeout;     /* Bus restarts the shared timeout per transfer */
    whal_Error startErr;    /* StartCom result */
    whal_Error endErr;      /* EndCom result */
    int ends;               /* EndCom calls */
    uint16_t addr;
    uint8_t logReg[SIM_LOG_MAX];
    uint8_t logVal[SIM_LOG_MAX];
    int logN;
    uint8_t pendingStatus;  /* Status register of the command in progress */
} sim;

static whal_Timeout g_timeout;

static void Sim_Reset(void)
{
    size_t i;

    memset(&sim, 0, sizeof(sim));
    for (i = 0; i < WHAL_TS50X_ID_SZ; i++)
        sim.serial[i] = (uint8_t)(0xA0 + i);
    sim.result = 0x02;
}

static void Sim_Start(uint8_t statusReg)
{
    sim.pendingStatus = statusReg;
    if (sim.pollsLeft == 0 && !sim.neverDone)
        sim.regs[statusReg] = (uint8_t)(0x01 | sim.result);
}

static void Sim_Write(uint8_t reg, uint8_t val)
{
    if (sim.logN < SIM_LOG_MAX) {
        sim.logReg[sim.logN] = reg;
        sim.logVal[sim.logN] = val;
        sim.logN++;
    }

    switch (reg) {
    case 0x87:
        sim.serialIdx = 0;
        Sim_Start(0x88);
        break;
    case 0x60:
        Sim_Start(0x64);
        break;
    case 0x68:
        Sim_Start(0x69);
        break;
    case 0x40:
        if (!sim.neverDone)
            sim.regs[0x02] &= (uint8_t)~val;
        break;
    case 0x8A:
        sim.regs[0x8A] ^= 0x02;
        break;
    case 0x64:
    case 0x69:
    case 0x88:
        if (val & 0x01)
            sim.regs[reg] = 0;
        break;
    default:
        sim.regs[reg] = val;
        break;
    }
}

static uint8_t Sim_Read(uint8_t reg)
{
    if (reg == 0x89)
        return sim.serial[sim.serialIdx++ % WHAL_TS50X_ID_SZ];
    if (reg == sim.pendingStatus && !sim.neverDone && sim.pollsLeft > 0) {
        if (--sim.pollsLeft == 0)
            sim.regs[reg] = (uint8_t)(0x01 | sim.result);
    }
    return sim.regs[reg];
}

static whal_Error MockI2cInit(whal_I2c *d) { (void)d; return WHAL_SUCCESS; }
static whal_Error MockI2cDeinit(whal_I2c *d) { (void)d; return WHAL_SUCCESS; }

static whal_Error MockI2cStartCom(whal_I2c *d, whal_I2c_ComCfg *c)
{
    (void)d;
    if (sim.startErr)
        return sim.startErr;
    sim.addr = c->addr;
    sim.sessions++;
    return WHAL_SUCCESS;
}

static whal_Error MockI2cEndCom(whal_I2c *d)
{
    (void)d;
    sim.sessions--;
    sim.ends++;
    return sim.endErr;
}

static whal_Error MockI2cTransfer(whal_I2c *d, whal_I2c_Msg *msgs, size_t n)
{
    uint8_t reg;
    uint8_t *data;
    size_t i;
    (void)d;

    sim.transfers++;
    if (sim.restartTimeout)
        g_timeout.startTick = g_timeout.GetTick();
    if (sim.failTransfer && sim.transfers == sim.failTransfer)
        return WHAL_EHARDWARE;
    if (n != 2 || msgs[0].dataSz != 1 ||
            (msgs[0].flags & WHAL_I2C_MSG_READ) ||
            !(msgs[1].flags & WHAL_I2C_MSG_STOP))
        return WHAL_EINVAL;

    reg = *(uint8_t *)msgs[0].data;
    data = (uint8_t *)msgs[1].data;
    for (i = 0; i < msgs[1].dataSz; i++) {
        if (msgs[1].flags & WHAL_I2C_MSG_READ)
            data[i] = Sim_Read((uint8_t)(reg + i));
        else
            Sim_Write((uint8_t)(reg + i), data[i]);
    }
    return WHAL_SUCCESS;
}

static const whal_I2cDriver mockI2cDriver = {
    .Init = MockI2cInit,
    .Deinit = MockI2cDeinit,
    .StartCom = MockI2cStartCom,
    .EndCom = MockI2cEndCom,
    .Transfer = MockI2cTransfer,
};

static whal_I2c g_i2c = { .base = 0, .driver = &mockI2cDriver, .cfg = NULL };
static whal_I2c_ComCfg g_comCfg = {
    .freq = 400000, .addr = WHAL_TS50X_I2C_ADDR, .addrSz = 7,
};

#ifdef WHAL_CFG_64BIT_TICK
static uint64_t g_tick;
static uint64_t MockGetTick(void) { return g_tick++; }
#else
static uint32_t g_tick;
static uint32_t MockGetTick(void) { return g_tick++; }
#endif
static whal_Timeout g_timeout = { .timeoutTicks = 20, .GetTick = MockGetTick };

static whal_Ts50x_Cfg g_cfg = {
    .i2c = &g_i2c, .comCfg = &g_comCfg, .timeout = &g_timeout,
};

static void Test_Ts50x_InitReadsRevision(void)
{
    uint8_t rev = 0xFF;

    Sim_Reset();
    sim.regs[0x8B] = 1;
    WHAL_ASSERT_EQ(whal_Ts50x_Init(&g_cfg), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(whal_Ts50x_GetRevision(&g_cfg, &rev), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(rev, 1);
    WHAL_ASSERT_EQ(sim.addr, WHAL_TS50X_I2C_ADDR);
    WHAL_ASSERT_EQ(sim.sessions, 0);
    WHAL_ASSERT_EQ(whal_Ts50x_Deinit(&g_cfg), WHAL_SUCCESS);
}

static void Test_Ts50x_BadConfig(void)
{
    whal_Ts50x_Cfg noBus = { .i2c = NULL, .comCfg = &g_comCfg };
    uint8_t rev;

    WHAL_ASSERT_EQ(whal_Ts50x_Init(&noBus), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Ts50x_Init(NULL), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Ts50x_GetRevision(&g_cfg, NULL), WHAL_EINVAL);
    WHAL_ASSERT_EQ(whal_Ts50x_GetRevision(NULL, &rev), WHAL_EINVAL);
}

static void Test_Ts50x_GetId(void)
{
    uint8_t id[WHAL_TS50X_ID_SZ + 4];
    size_t idSz = sizeof(id);

    Sim_Reset();
    sim.pollsLeft = 3;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(idSz, WHAL_TS50X_ID_SZ);
    WHAL_ASSERT_MEM_EQ(id, sim.serial, WHAL_TS50X_ID_SZ);
    /* Clear stale done, start, clear done */
    WHAL_ASSERT_EQ(sim.logN, 3);
    WHAL_ASSERT_EQ(sim.logReg[0], 0x88);
    WHAL_ASSERT_EQ(sim.logReg[1], 0x87);
    WHAL_ASSERT_EQ(sim.logVal[1], 0x01);
    WHAL_ASSERT_EQ(sim.logReg[2], 0x88);
    WHAL_ASSERT_EQ(sim.logVal[2], 0x01);
    WHAL_ASSERT_EQ(sim.regs[0x88], 0);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

static void Test_Ts50x_GetIdErrors(void)
{
    uint8_t id[WHAL_TS50X_ID_SZ];
    size_t idSz = WHAL_TS50X_ID_SZ - 1;

    Sim_Reset();
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_EINVAL);
    WHAL_ASSERT_EQ(sim.transfers, 0);

    idSz = sizeof(id);
    sim.result = 0;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(sim.sessions, 0);

    Sim_Reset();
    sim.failTransfer = 3;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(sim.sessions, 0);

    /* A done and success left from an earlier command must not be taken
     * as this command's result */
    Sim_Reset();
    sim.regs[0x88] = 0x03;
    sim.pollsLeft = 2;
    sim.result = 0;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_EHARDWARE);
}

static void Test_Ts50x_BusSession(void)
{
    uint8_t rev;

    /* A failed StartCom is returned without touching the bus */
    Sim_Reset();
    sim.startErr = WHAL_ENOTREADY;
    WHAL_ASSERT_EQ(whal_Ts50x_GetRevision(&g_cfg, &rev), WHAL_ENOTREADY);
    WHAL_ASSERT_EQ(sim.transfers, 0);
    WHAL_ASSERT_EQ(sim.ends, 0);

    /* A failed EndCom fails an otherwise good operation */
    Sim_Reset();
    sim.endErr = WHAL_EHARDWARE;
    WHAL_ASSERT_EQ(whal_Ts50x_GetRevision(&g_cfg, &rev), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(sim.ends, 1);

    /* The operation's own error wins over an EndCom error */
    Sim_Reset();
    sim.endErr = WHAL_EHARDWARE;
    sim.failTransfer = 1;
    WHAL_ASSERT_EQ(whal_Ts50x_ToggleFatal(&g_cfg, &rev), WHAL_EHARDWARE);
    sim.failTransfer = 0;
    sim.neverDone = 1;
#ifndef WHAL_CFG_NO_TIMEOUT
    WHAL_ASSERT_EQ(whal_Ts50x_LedsOff(&g_cfg, 1, 1), WHAL_ETIMEOUT);
#endif
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

static void Test_Ts50x_GetStatus(void)
{
    whal_Ts50x_Status s;

    Sim_Reset();
    sim.regs[0x00] = 0x03;
    sim.regs[0x01] = 0x01;
    sim.regs[0x02] = 0x06;
    sim.regs[0x04] = 0x78;
    sim.regs[0x05] = 0x56;
    sim.regs[0x06] = 0x34;
    sim.regs[0x07] = 0x12;
    sim.regs[0x0E] = 0x03;
    memset(&s, 0xEE, sizeof(s));
    WHAL_ASSERT_EQ(whal_Ts50x_GetStatus(&g_cfg, &s), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(WHAL_TS50X_FLASH_PRESENT(&s, 1), 1);
    WHAL_ASSERT_EQ(WHAL_TS50X_FLASH_AUTH_OK(&s, 0), 1);
    WHAL_ASSERT_EQ(WHAL_TS50X_FLASH_AUTH_OK(&s, 1), 0);
    WHAL_ASSERT_EQ(WHAL_TS50X_FLASH_ISOLATED(&s, 0), 0);
    WHAL_ASSERT_EQ(WHAL_TS50X_FLASH_ISOLATED(&s, 1), 1);
    WHAL_ASSERT_EQ(WHAL_TS50X_AP_RUNNING(&s), 1);
    WHAL_ASSERT_EQ(s.imageAuth, 0x12345678);
    WHAL_ASSERT_EQ(s.apCfgStatus, 0x03);
    WHAL_ASSERT_EQ(sim.logN, 0);
    WHAL_ASSERT_EQ(sim.sessions, 0);

    /* A failed read must not fold a stale byte into imageAuth */
    sim.transfers = 0;
    sim.failTransfer = 6;
    WHAL_ASSERT_EQ(whal_Ts50x_GetStatus(&g_cfg, &s), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(s.imageAuth, 0x78);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

static void Test_Ts50x_ReleaseFlash(void)
{
    Sim_Reset();
    sim.regs[0x02] = 0x03;
    WHAL_ASSERT_EQ(whal_Ts50x_ReleaseFlash(&g_cfg, WHAL_TS50X_COMPONENT_1),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(sim.logReg[0], 0x40);
    WHAL_ASSERT_EQ(sim.logVal[0], 0x02);
    WHAL_ASSERT_EQ(sim.regs[0x02], 0x01);
    WHAL_ASSERT_EQ(whal_Ts50x_ReleaseFlash(&g_cfg, 2), WHAL_EINVAL);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

static void Test_Ts50x_RestoreImage(void)
{
    uint8_t sts = 0;

    Sim_Reset();
    sim.pollsLeft = 2;
    WHAL_ASSERT_EQ(whal_Ts50x_RestoreImage(&g_cfg, 5, 1, &sts),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(sts, 0x03);
    /* Clear stale done, reset enable, start with image, clear done */
    WHAL_ASSERT_EQ(sim.logN, 4);
    WHAL_ASSERT_EQ(sim.logReg[0], 0x64);
    WHAL_ASSERT_EQ(sim.logReg[1], 0x61);
    WHAL_ASSERT_EQ(sim.logVal[1], 0x01);
    WHAL_ASSERT_EQ(sim.logReg[2], 0x60);
    WHAL_ASSERT_EQ(sim.logVal[2], 0x01 | (5 << 3));
    WHAL_ASSERT_EQ(sim.logReg[3], 0x64);
    WHAL_ASSERT_EQ(sim.logVal[3], 0x01);

    WHAL_ASSERT_EQ(whal_Ts50x_RestoreImage(&g_cfg,
                   WHAL_TS50X_IMAGE_MAX + 1, 0, &sts), WHAL_EINVAL);

    /* Device reports restore copy failed */
    Sim_Reset();
    sim.result = 0x08;
    WHAL_ASSERT_EQ(whal_Ts50x_RestoreImage(&g_cfg, 0, 0, &sts),
                   WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(sts, 0x09);
    WHAL_ASSERT_EQ(sim.logVal[1], 0x00);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

static void Test_Ts50x_ToggleFatal(void)
{
    uint8_t released = 0xFF;

    Sim_Reset();
    WHAL_ASSERT_EQ(whal_Ts50x_ToggleFatal(&g_cfg, &released),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(released, 1);
    WHAL_ASSERT_EQ(whal_Ts50x_ToggleFatal(&g_cfg, &released),
                   WHAL_SUCCESS);
    WHAL_ASSERT_EQ(released, 0);
    WHAL_ASSERT_EQ(whal_Ts50x_ToggleFatal(&g_cfg, NULL), WHAL_EINVAL);
}

static void Test_Ts50x_LedsOff(void)
{
    Sim_Reset();
    WHAL_ASSERT_EQ(whal_Ts50x_LedsOff(&g_cfg, 1, 0), WHAL_SUCCESS);
    WHAL_ASSERT_EQ(sim.logN, 3);
    WHAL_ASSERT_EQ(sim.logReg[0], 0x69);
    WHAL_ASSERT_EQ(sim.logReg[1], 0x68);
    WHAL_ASSERT_EQ(sim.logVal[1], 0x01 | 0x02);
    WHAL_ASSERT_EQ(sim.logReg[2], 0x69);
    WHAL_ASSERT_EQ(sim.regs[0x69], 0);

    Sim_Reset();
    sim.result = 0;
    WHAL_ASSERT_EQ(whal_Ts50x_LedsOff(&g_cfg, 0, 1), WHAL_EHARDWARE);
    WHAL_ASSERT_EQ(sim.logVal[1], 0x01 | 0x04);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}

#ifndef WHAL_CFG_NO_TIMEOUT
static void Test_Ts50x_Timeout(void)
{
    uint8_t id[WHAL_TS50X_ID_SZ];
    size_t idSz = sizeof(id);

    Sim_Reset();
    sim.neverDone = 1;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(sim.sessions, 0);

    sim.regs[0x02] = 0x01;
    WHAL_ASSERT_EQ(whal_Ts50x_ReleaseFlash(&g_cfg, WHAL_TS50X_COMPONENT_0),
                   WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(whal_Ts50x_LedsOff(&g_cfg, 1, 1), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(sim.sessions, 0);

    /* A bus driver restarting the shared timeout must not stop the poll
     * from timing out */
    sim.restartTimeout = 1;
    WHAL_ASSERT_EQ(whal_Ts50x_GetId(&g_cfg, id, &idSz), WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(whal_Ts50x_ReleaseFlash(&g_cfg, WHAL_TS50X_COMPONENT_0),
                   WHAL_ETIMEOUT);
    WHAL_ASSERT_EQ(sim.sessions, 0);
}
#endif

void whal_Test_Ts50x(void)
{
    WHAL_TEST_SUITE_START("ts50x_rot");
    WHAL_TEST(Test_Ts50x_InitReadsRevision);
    WHAL_TEST(Test_Ts50x_BadConfig);
    WHAL_TEST(Test_Ts50x_GetId);
    WHAL_TEST(Test_Ts50x_GetIdErrors);
    WHAL_TEST(Test_Ts50x_BusSession);
    WHAL_TEST(Test_Ts50x_GetStatus);
    WHAL_TEST(Test_Ts50x_ReleaseFlash);
    WHAL_TEST(Test_Ts50x_RestoreImage);
    WHAL_TEST(Test_Ts50x_ToggleFatal);
    WHAL_TEST(Test_Ts50x_LedsOff);
#ifndef WHAL_CFG_NO_TIMEOUT
    WHAL_TEST(Test_Ts50x_Timeout);
#endif
    WHAL_TEST_SUITE_END();
}
