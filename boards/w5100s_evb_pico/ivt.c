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
void SVC_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PendSV_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SysTick_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));

/* RP2040 interrupts (datasheet 2.3.2) */
void TIMER0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIMER1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIMER2_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void TIMER3_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PWM_WRAP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void USBCTRL_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void XIP_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PIO0_0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PIO0_1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PIO1_0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PIO1_1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DMA0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DMA1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void IO_BANK0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void IO_QSPI_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SIO_PROC0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SIO_PROC1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void CLOCKS_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SPI1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void UART1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void ADC_FIFO_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C0_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void I2C1_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));
void RTC_IRQHandler() __attribute__((weak, noreturn, alias("Default_Handler")));

#define RESERVED Default_Handler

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

void (* const interrupt_vector_table[])() __attribute__((section(".isr_vector"))) = {
    (void (*)())_estack,
    Reset_Handler,
    NMI_Handler,
    HardFault_Handler,
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    SVC_Handler,
    RESERVED,                                   /* Reserved */
    RESERVED,                                   /* Reserved */
    PendSV_Handler,
    SysTick_Handler,
    /* RP2040 interrupts */
    TIMER0_IRQHandler,                      /* 0 */
    TIMER1_IRQHandler,                      /* 1 */
    TIMER2_IRQHandler,                      /* 2 */
    TIMER3_IRQHandler,                      /* 3 */
    PWM_WRAP_IRQHandler,                    /* 4 */
    USBCTRL_IRQHandler,                     /* 5 */
    XIP_IRQHandler,                         /* 6 */
    PIO0_0_IRQHandler,                      /* 7 */
    PIO0_1_IRQHandler,                      /* 8 */
    PIO1_0_IRQHandler,                      /* 9 */
    PIO1_1_IRQHandler,                      /* 10 */
    DMA0_IRQHandler,                        /* 11 */
    DMA1_IRQHandler,                        /* 12 */
    IO_BANK0_IRQHandler,                    /* 13 */
    IO_QSPI_IRQHandler,                     /* 14 */
    SIO_PROC0_IRQHandler,                   /* 15 */
    SIO_PROC1_IRQHandler,                   /* 16 */
    CLOCKS_IRQHandler,                      /* 17 */
    SPI0_IRQHandler,                        /* 18 */
    SPI1_IRQHandler,                        /* 19 */
    UART0_IRQHandler,                       /* 20 */
    UART1_IRQHandler,                       /* 21 */
    ADC_FIFO_IRQHandler,                    /* 22 */
    I2C0_IRQHandler,                        /* 23 */
    I2C1_IRQHandler,                        /* 24 */
    RTC_IRQHandler,                         /* 25 */
};

void __attribute__((naked)) Reset_Handler()
{
    __asm__("ldr r0, =_estack\n\t"
            "mov sp, r0");

    /* Copy data section from flash to RAM */
    uint32_t data_section_size = _edata - _sdata;
    memcpy(_sdata, _sidata, data_section_size * 4);

    /* Zero out bss */
    uint32_t bss_section_size = _ebss - _sbss;
    memset(_sbss, 0, bss_section_size * 4);

    /* Set Interrupt Vector Table Offset */
    uint32_t *vtor = (uint32_t *)0xE000ED08;
    *vtor = (uint32_t)interrupt_vector_table;

    main();
}
