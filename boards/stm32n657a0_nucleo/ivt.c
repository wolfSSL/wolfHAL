/* ivt.c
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
#include <stddef.h>

extern uint32_t _estack[];
extern uint32_t _sidata[];
extern uint32_t _sdata[];
extern uint32_t _edata[];
extern uint32_t _sbss[];
extern uint32_t _ebss[];

extern void main();

void __attribute__((naked,noreturn)) Default_Handler()
{
    while(1);
}

void Reset_Handler() __attribute__((weak));
void NMI_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HardFault_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MemManage_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void BusFault_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UsageFault_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SecureFault_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SVC_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DebugMon_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PendSV_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SysTick_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));

/* STM32N657 IRQ handlers (key positions from RM0486) */
void PVD_PVM_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DTS_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RCC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LOCKUP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CACHE_ECC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TCM_ECC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void BKP_ECC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FPU_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RTC_S_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TAMP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RIFSC_TAMPER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void IAC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RCC_S_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RTC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void IWDG_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void WWDG_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI7_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI8_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI9_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI10_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI11_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI12_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI13_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI14_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void EXTI15_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SAES_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CRYP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PKA_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HASH_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RNG_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MCE1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MCE2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MCE3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MCE4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void ADC1_2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CSI_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DCMIPP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PAHB_ERR_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void NPU0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void NPU1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void NPU2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void NPU3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CACHEAXI_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LTDC_LO_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LTDC_LO_ERR_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DMA2D_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void JPEG_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void VENC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GFXMMU_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GFXTIM_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPU2D_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPU2D_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void ICACHE_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel7_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel8_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel9_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel10_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel11_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel12_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel13_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel14_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void HPDMA1_Channel15_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel7_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel8_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel9_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel10_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel11_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel12_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel13_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel14_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void GPDMA1_Channel15_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C1_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C1_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C2_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C2_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C3_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C3_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C4_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C4_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I3C1_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I3C1_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I3C2_EV_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I3C2_ER_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM1_BRK_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM1_UP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM1_TRG_COM_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM1_CC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM7_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM8_BRK_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM8_UP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM8_TRG_COM_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM8_CC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM9_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM10_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM11_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM12_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM13_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM14_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM15_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM16_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM17_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIM18_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPTIM1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPTIM2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPTIM3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPTIM4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPTIM5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void ADF1_FLT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDF1_FLT5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SAI1_A_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SAI1_B_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SAI2_A_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SAI2_B_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPDIFRX1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USART1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USART2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USART3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART4_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART5_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USART6_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART7_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART8_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART9_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USART10_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LPUART1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void XSPI1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void XSPI2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void XSPI3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FMC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SDMMC1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SDMMC2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UCPD1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USB1_OTG_HS_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USB2_OTG_HS_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void ETH1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN1_IT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN1_IT1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN2_IT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN2_IT1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN3_IT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN3_IT1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void FDCAN_CU_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void MDIOS_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DCMI_PSSI_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void WAKEUP_PIN_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CTI_INT0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CTI_INT1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LTDC_UP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void LTDC_UP_ERR_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));

#define RESERVED Default_Handler

/*
 * Cortex-M55 vector table for STM32N657.
 * IRQ positions 0-194 from RM0486. Gaps filled with RESERVED.
 */
void (* const interrupt_vector_table[])() __attribute__((section(".isr_vector"))) = {
    (void (*)())_estack,       /* Initial stack pointer */
    Reset_Handler,              /* Reset */
    NMI_Handler,                /* NMI */
    HardFault_Handler,          /* Hard fault */
    MemManage_Handler,          /* Memory management fault */
    BusFault_Handler,           /* Bus fault */
    UsageFault_Handler,         /* Usage fault */
    SecureFault_Handler,        /* Secure fault */
    RESERVED,                   /* Reserved */
    RESERVED,                   /* Reserved */
    RESERVED,                   /* Reserved */
    SVC_Handler,                /* SVCall */
    DebugMon_Handler,           /* Debug monitor */
    RESERVED,                   /* Reserved */
    PendSV_Handler,             /* PendSV */
    SysTick_Handler,            /* SysTick */
    /* External interrupts (position 0+) */
    PVD_PVM_IRQHandler,         /*  0: PVD_PVM */
    RESERVED,                   /*  1 */
    DTS_IRQHandler,             /*  2: DTS */
    RCC_IRQHandler,             /*  3: RCC */
    LOCKUP_IRQHandler,          /*  4: Lockup */
    CACHE_ECC_IRQHandler,       /*  5: Cache ECC */
    TCM_ECC_IRQHandler,         /*  6: TCM ECC */
    BKP_ECC_IRQHandler,         /*  7: BKP_ECC */
    FPU_IRQHandler,             /*  8: FPU */
    RESERVED,                   /*  9 */
    RTC_S_IRQHandler,           /* 10: RTC_S */
    TAMP_IRQHandler,            /* 11: TAMP */
    RIFSC_TAMPER_IRQHandler,    /* 12: RIFSC_TAMPER */
    IAC_IRQHandler,             /* 13: IAC */
    RCC_S_IRQHandler,           /* 14: RCC_S */
    RESERVED,                   /* 15 */
    RTC_IRQHandler,             /* 16: RTC */
    RESERVED,                   /* 17 */
    IWDG_IRQHandler,            /* 18: IWDG */
    WWDG_IRQHandler,            /* 19: WWDG */
    EXTI0_IRQHandler,           /* 20: EXTI line 0 */
    EXTI1_IRQHandler,           /* 21: EXTI line 1 */
    EXTI2_IRQHandler,           /* 22: EXTI line 2 */
    EXTI3_IRQHandler,           /* 23: EXTI line 3 */
    EXTI4_IRQHandler,           /* 24: EXTI line 4 */
    EXTI5_IRQHandler,           /* 25: EXTI line 5 */
    EXTI6_IRQHandler,           /* 26: EXTI line 6 */
    EXTI7_IRQHandler,           /* 27: EXTI line 7 */
    EXTI8_IRQHandler,           /* 28: EXTI line 8 */
    EXTI9_IRQHandler,           /* 29: EXTI line 9 */
    EXTI10_IRQHandler,          /* 30: EXTI line 10 */
    EXTI11_IRQHandler,          /* 31: EXTI line 11 */
    EXTI12_IRQHandler,          /* 32: EXTI line 12 */
    EXTI13_IRQHandler,          /* 33: EXTI line 13 */
    EXTI14_IRQHandler,          /* 34: EXTI line 14 */
    EXTI15_IRQHandler,          /* 35: EXTI line 15 */
    SAES_IRQHandler,            /* 36: SAES */
    CRYP_IRQHandler,            /* 37: CRYP */
    PKA_IRQHandler,             /* 38: PKA */
    HASH_IRQHandler,            /* 39: HASH */
    RNG_IRQHandler,             /* 40: RNG */
    RESERVED,                   /* 41 */
    MCE1_IRQHandler,            /* 42: MCE1 */
    MCE2_IRQHandler,            /* 43: MCE2 */
    MCE3_IRQHandler,            /* 44: MCE3 */
    MCE4_IRQHandler,            /* 45: MCE4 */
    ADC1_2_IRQHandler,          /* 46: ADC1_2 */
    CSI_IRQHandler,             /* 47: CSI */
    DCMIPP_IRQHandler,          /* 48: DCMIPP */
    RESERVED,                   /* 49 */
    RESERVED,                   /* 50 */
    RESERVED,                   /* 51 */
    PAHB_ERR_IRQHandler,        /* 52: PAHB_ERR */
    NPU0_IRQHandler,            /* 53: NPU0 */
    NPU1_IRQHandler,            /* 54: NPU1 */
    NPU2_IRQHandler,            /* 55: NPU2 */
    NPU3_IRQHandler,            /* 56: NPU3 */
    CACHEAXI_IRQHandler,        /* 57: CACHEAXI */
    LTDC_LO_IRQHandler,         /* 58: LTDC_LO */
    LTDC_LO_ERR_IRQHandler,     /* 59: LTDC_LO_ERR */
    DMA2D_IRQHandler,           /* 60: DMA2D */
    JPEG_IRQHandler,            /* 61: JPEG */
    VENC_IRQHandler,            /* 62: VENC */
    GFXMMU_IRQHandler,          /* 63: GFXMMU */
    GFXTIM_IRQHandler,          /* 64: GFXTIM */
    GPU2D_IRQHandler,           /* 65: GPU2D */
    GPU2D_ER_IRQHandler,        /* 66: GPU2D_ER */
    ICACHE_IRQHandler,          /* 67: ICACHE */
    HPDMA1_Channel0_IRQHandler, /* 68: HPDMA1_Channel0 */
    HPDMA1_Channel1_IRQHandler, /* 69: HPDMA1_Channel1 */
    HPDMA1_Channel2_IRQHandler, /* 70: HPDMA1_Channel2 */
    HPDMA1_Channel3_IRQHandler, /* 71: HPDMA1_Channel3 */
    HPDMA1_Channel4_IRQHandler, /* 72: HPDMA1_Channel4 */
    HPDMA1_Channel5_IRQHandler, /* 73: HPDMA1_Channel5 */
    HPDMA1_Channel6_IRQHandler, /* 74: HPDMA1_Channel6 */
    HPDMA1_Channel7_IRQHandler, /* 75: HPDMA1_Channel7 */
    HPDMA1_Channel8_IRQHandler, /* 76: HPDMA1_Channel8 */
    HPDMA1_Channel9_IRQHandler, /* 77: HPDMA1_Channel9 */
    HPDMA1_Channel10_IRQHandler, /* 78: HPDMA1_Channel10 */
    HPDMA1_Channel11_IRQHandler, /* 79: HPDMA1_Channel11 */
    HPDMA1_Channel12_IRQHandler, /* 80: HPDMA1_Channel12 */
    HPDMA1_Channel13_IRQHandler, /* 81: HPDMA1_Channel13 */
    HPDMA1_Channel14_IRQHandler, /* 82: HPDMA1_Channel14 */
    HPDMA1_Channel15_IRQHandler, /* 83: HPDMA1_Channel15 */
    GPDMA1_Channel0_IRQHandler, /* 84: GPDMA1 channel 0 */
    GPDMA1_Channel1_IRQHandler, /* 85: GPDMA1 channel 1 */
    GPDMA1_Channel2_IRQHandler, /* 86: GPDMA1 channel 2 */
    GPDMA1_Channel3_IRQHandler, /* 87: GPDMA1 channel 3 */
    GPDMA1_Channel4_IRQHandler, /* 88: GPDMA1 channel 4 */
    GPDMA1_Channel5_IRQHandler, /* 89: GPDMA1 channel 5 */
    GPDMA1_Channel6_IRQHandler, /* 90: GPDMA1 channel 6 */
    GPDMA1_Channel7_IRQHandler, /* 91: GPDMA1 channel 7 */
    GPDMA1_Channel8_IRQHandler, /* 92: GPDMA1 channel 8 */
    GPDMA1_Channel9_IRQHandler, /* 93: GPDMA1 channel 9 */
    GPDMA1_Channel10_IRQHandler, /* 94: GPDMA1 channel 10 */
    GPDMA1_Channel11_IRQHandler, /* 95: GPDMA1 channel 11 */
    GPDMA1_Channel12_IRQHandler, /* 96: GPDMA1 channel 12 */
    GPDMA1_Channel13_IRQHandler, /* 97: GPDMA1 channel 13 */
    GPDMA1_Channel14_IRQHandler, /* 98: GPDMA1 channel 14 */
    GPDMA1_Channel15_IRQHandler, /* 99: GPDMA1 channel 15 */
    I2C1_EV_IRQHandler,         /* 100: I2C1_EV */
    I2C1_ER_IRQHandler,         /* 101: I2C1_ER */
    I2C2_EV_IRQHandler,         /* 102: I2C2_EV */
    I2C2_ER_IRQHandler,         /* 103: I2C2_ER */
    I2C3_EV_IRQHandler,         /* 104: I2C3_EV */
    I2C3_ER_IRQHandler,         /* 105: I2C3_ER */
    I2C4_EV_IRQHandler,         /* 106: I2C4_EV */
    I2C4_ER_IRQHandler,         /* 107: I2C4_ER */
    I3C1_EV_IRQHandler,         /* 108: I3C1_EV */
    I3C1_ER_IRQHandler,         /* 109: I3C1_ER */
    I3C2_EV_IRQHandler,         /* 110: I3C2_EV */
    I3C2_ER_IRQHandler,         /* 111: I3C2_ER */
    TIM1_BRK_IRQHandler,        /* 112: TIM1_BRK */
    TIM1_UP_IRQHandler,         /* 113: TIM1_UP */
    TIM1_TRG_COM_IRQHandler,    /* 114: TIM1_TRG_COM */
    TIM1_CC_IRQHandler,         /* 115: TIM1_CC */
    TIM2_IRQHandler,            /* 116: TIM2 */
    TIM3_IRQHandler,            /* 117: TIM3 */
    TIM4_IRQHandler,            /* 118: TIM4 */
    TIM5_IRQHandler,            /* 119: TIM5 */
    TIM6_IRQHandler,            /* 120: TIM6 */
    TIM7_IRQHandler,            /* 121: TIM7 */
    TIM8_BRK_IRQHandler,        /* 122: TIM8_BRK */
    TIM8_UP_IRQHandler,         /* 123: TIM8_UP */
    TIM8_TRG_COM_IRQHandler,    /* 124: TIM8_TRG_COM */
    TIM8_CC_IRQHandler,         /* 125: TIM8_CC */
    TIM9_IRQHandler,            /* 126: TIM9 */
    TIM10_IRQHandler,           /* 127: TIM10 */
    TIM11_IRQHandler,           /* 128: TIM11 */
    TIM12_IRQHandler,           /* 129: TIM12 */
    TIM13_IRQHandler,           /* 130: TIM13 */
    TIM14_IRQHandler,           /* 131: TIM14 */
    TIM15_IRQHandler,           /* 132: TIM15 */
    TIM16_IRQHandler,           /* 133: TIM16 */
    TIM17_IRQHandler,           /* 134: TIM17 */
    TIM18_IRQHandler,           /* 135: TIM18 */
    LPTIM1_IRQHandler,          /* 136: LPTIM1 */
    LPTIM2_IRQHandler,          /* 137: LPTIM2 */
    LPTIM3_IRQHandler,          /* 138: LPTIM3 */
    LPTIM4_IRQHandler,          /* 139: LPTIM4 */
    LPTIM5_IRQHandler,          /* 140: LPTIM5 */
    ADF1_FLT0_IRQHandler,       /* 141: ADF1_FLT0 */
    MDF1_FLT0_IRQHandler,       /* 142: MDF1_FLT0 */
    MDF1_FLT1_IRQHandler,       /* 143: MDF1_FLT1 */
    MDF1_FLT2_IRQHandler,       /* 144: MDF1_FLT2 */
    MDF1_FLT3_IRQHandler,       /* 145: MDF1_FLT3 */
    MDF1_FLT4_IRQHandler,       /* 146: MDF1_FLT4 */
    MDF1_FLT5_IRQHandler,       /* 147: MDF1_FLT5 */
    SAI1_A_IRQHandler,          /* 148: SAI1_A */
    SAI1_B_IRQHandler,          /* 149: SAI1_B */
    SAI2_A_IRQHandler,          /* 150: SAI2_A */
    SAI2_B_IRQHandler,          /* 151: SAI2_B */
    SPDIFRX1_IRQHandler,        /* 152: SPDIFRX1 */
    SPI1_IRQHandler,            /* 153: SPI1 */
    SPI2_IRQHandler,            /* 154: SPI2 */
    SPI3_IRQHandler,            /* 155: SPI3 */
    SPI4_IRQHandler,            /* 156: SPI4 */
    SPI5_IRQHandler,            /* 157: SPI5 */
    SPI6_IRQHandler,            /* 158: SPI6 */
    USART1_IRQHandler,          /* 159: USART1 */
    USART2_IRQHandler,          /* 160: USART2 */
    USART3_IRQHandler,          /* 161: USART3 */
    UART4_IRQHandler,           /* 162: UART4 */
    UART5_IRQHandler,           /* 163: UART5 */
    USART6_IRQHandler,          /* 164: USART6 */
    UART7_IRQHandler,           /* 165: UART7 */
    UART8_IRQHandler,           /* 166: UART8 */
    UART9_IRQHandler,           /* 167: UART9 */
    USART10_IRQHandler,         /* 168: USART10 */
    LPUART1_IRQHandler,         /* 169: LPUART1 */
    XSPI1_IRQHandler,           /* 170: XSPI1 */
    XSPI2_IRQHandler,           /* 171: XSPI2 */
    XSPI3_IRQHandler,           /* 172: XSPI3 */
    FMC_IRQHandler,             /* 173: FMC */
    SDMMC1_IRQHandler,          /* 174: SDMMC1 */
    SDMMC2_IRQHandler,          /* 175: SDMMC2 */
    UCPD1_IRQHandler,           /* 176: UCPD1 */
    USB1_OTG_HS_IRQHandler,     /* 177: USB1_OTG_HS */
    USB2_OTG_HS_IRQHandler,     /* 178: USB2_OTG_HS */
    ETH1_IRQHandler,            /* 179: ETH1 */
    FDCAN1_IT0_IRQHandler,      /* 180: FDCAN1_IT0 */
    FDCAN1_IT1_IRQHandler,      /* 181: FDCAN1_IT1 */
    FDCAN2_IT0_IRQHandler,      /* 182: FDCAN2_IT0 */
    FDCAN2_IT1_IRQHandler,      /* 183: FDCAN2_IT1 */
    FDCAN3_IT0_IRQHandler,      /* 184: FDCAN3_IT0 */
    FDCAN3_IT1_IRQHandler,      /* 185: FDCAN3_IT1 */
    FDCAN_CU_IRQHandler,        /* 186: FDCAN_CU */
    MDIOS_IRQHandler,           /* 187: MDIOS */
    DCMI_PSSI_IRQHandler,       /* 188: DCMI_PSSI */
    WAKEUP_PIN_IRQHandler,      /* 189: WAKEUP_PIN */
    CTI_INT0_IRQHandler,        /* 190: CTI_INT0 */
    CTI_INT1_IRQHandler,        /* 191: CTI_INT1 */
    RESERVED,                   /* 192 */
    LTDC_UP_IRQHandler,         /* 193: LTDC_UP */
    LTDC_UP_ERR_IRQHandler,     /* 194: LTDC_UP_ERR */
};

void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;

    for (size_t i = 0; i < n; i++)
        d[i] = s[i];

    return dest;
}

void *memset(void *s, int c, size_t n)
{
    unsigned char *p = s;
    unsigned char v = (unsigned char)c;

    for (size_t i = 0; i < n; i++)
        p[i] = v;

    return s;
}

void __attribute__((naked)) Reset_Handler()
{
    /* Copy data section from load address to RAM */
    uint32_t data_section_size = _edata - _sdata;
    memcpy(_sdata, _sidata, data_section_size*4);

    /* Zero out bss */
    uint32_t bss_section_size = _ebss - _sbss;
    memset(_sbss, 0, bss_section_size*4);

    /* Set Interrupt Vector Table Offset */
    uint32_t *vtor = (uint32_t *)0xE000ED08;
    *vtor = (uint32_t)interrupt_vector_table;

    main();
}
