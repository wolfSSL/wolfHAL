/* esp32c6_rf_phy.c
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wolfHAL/rf_phy/esp32c6_rf_phy.h>
#include <wolfHAL/error.h>

/* Calibration table the PHY library fills during a full calibration. */
#define PHY_CAL_DATA_SZ                 1904
#define PHY_RF_CAL_FULL                 2

/* Espressif PHY and baseband library entry points (libphy.a, libbtbb.a) and
 * ROM routines (esp32c6.rom.ld). */
extern void phy_init_param_set(uint8_t param);
extern void phy_bbpll_en_usb(bool en);
extern int register_chipv7_phy(const void *initData, void *calData,
                               int calMode);
extern void phy_wakeup_init(void);
extern void phy_close_rf(void);
extern void phy_xpd_tsens(void);
extern void bt_bb_v2_init_cmplx(int printVersion);
extern void ets_update_cpu_frequency(uint32_t ticksPerUs);

static uint8_t s_phyCalData[PHY_CAL_DATA_SZ];
static bool s_calibrated;

whal_Error whal_Esp32c6_RfPhy_Enable(uint32_t cpuFreqMhz)
{
    ets_update_cpu_frequency(cpuFreqMhz);

    if (s_calibrated) {
        phy_wakeup_init();
        return WHAL_SUCCESS;
    }

    /* Bring the shared front end up idle rather than in Wi-Fi receive */
    phy_init_param_set(1);
    phy_bbpll_en_usb(true);
    register_chipv7_phy(NULL, s_phyCalData, PHY_RF_CAL_FULL);
    s_calibrated = true;

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_RfPhy_Disable(void)
{
    phy_close_rf();
    phy_xpd_tsens();

    return WHAL_SUCCESS;
}

whal_Error whal_Esp32c6_RfPhy_EnableBtBb(void)
{
    bt_bb_v2_init_cmplx(1);

    return WHAL_SUCCESS;
}

/* Symbols the PHY and baseband libraries expect from ESP-IDF. */

int phy_printf(const char *format, ...)
{
    (void)format;

    return 0;
}

int rtc_clk_xtal_freq_get(void)
{
    return 40;
}
