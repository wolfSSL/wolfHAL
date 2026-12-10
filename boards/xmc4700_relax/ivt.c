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
void SVC_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void DebugMon_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void PendSV_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));
void SysTick_Handler() __attribute__((weak, noreturn, alias("Default_Handler")));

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
    MemManage_Handler,
    BusFault_Handler,
    UsageFault_Handler,
    RESERVED,                          /* Reserved */
    RESERVED,                          /* Reserved */
    RESERVED,                          /* Reserved */
    RESERVED,                          /* Reserved */
    SVC_Handler,
    DebugMon_Handler,
    RESERVED,                          /* Reserved */
    PendSV_Handler,
    SysTick_Handler,
    /* XMC4700 interrupts 0-111 (RM Table 4-3): unused here */
    Default_Handler,                   /* 0 */
    Default_Handler,                   /* 1 */
    Default_Handler,                   /* 2 */
    Default_Handler,                   /* 3 */
    Default_Handler,                   /* 4 */
    Default_Handler,                   /* 5 */
    Default_Handler,                   /* 6 */
    Default_Handler,                   /* 7 */
    Default_Handler,                   /* 8 */
    Default_Handler,                   /* 9 */
    Default_Handler,                   /* 10 */
    Default_Handler,                   /* 11 */
    Default_Handler,                   /* 12 */
    Default_Handler,                   /* 13 */
    Default_Handler,                   /* 14 */
    Default_Handler,                   /* 15 */
    Default_Handler,                   /* 16 */
    Default_Handler,                   /* 17 */
    Default_Handler,                   /* 18 */
    Default_Handler,                   /* 19 */
    Default_Handler,                   /* 20 */
    Default_Handler,                   /* 21 */
    Default_Handler,                   /* 22 */
    Default_Handler,                   /* 23 */
    Default_Handler,                   /* 24 */
    Default_Handler,                   /* 25 */
    Default_Handler,                   /* 26 */
    Default_Handler,                   /* 27 */
    Default_Handler,                   /* 28 */
    Default_Handler,                   /* 29 */
    Default_Handler,                   /* 30 */
    Default_Handler,                   /* 31 */
    Default_Handler,                   /* 32 */
    Default_Handler,                   /* 33 */
    Default_Handler,                   /* 34 */
    Default_Handler,                   /* 35 */
    Default_Handler,                   /* 36 */
    Default_Handler,                   /* 37 */
    Default_Handler,                   /* 38 */
    Default_Handler,                   /* 39 */
    Default_Handler,                   /* 40 */
    Default_Handler,                   /* 41 */
    Default_Handler,                   /* 42 */
    Default_Handler,                   /* 43 */
    Default_Handler,                   /* 44 */
    Default_Handler,                   /* 45 */
    Default_Handler,                   /* 46 */
    Default_Handler,                   /* 47 */
    Default_Handler,                   /* 48 */
    Default_Handler,                   /* 49 */
    Default_Handler,                   /* 50 */
    Default_Handler,                   /* 51 */
    Default_Handler,                   /* 52 */
    Default_Handler,                   /* 53 */
    Default_Handler,                   /* 54 */
    Default_Handler,                   /* 55 */
    Default_Handler,                   /* 56 */
    Default_Handler,                   /* 57 */
    Default_Handler,                   /* 58 */
    Default_Handler,                   /* 59 */
    Default_Handler,                   /* 60 */
    Default_Handler,                   /* 61 */
    Default_Handler,                   /* 62 */
    Default_Handler,                   /* 63 */
    Default_Handler,                   /* 64 */
    Default_Handler,                   /* 65 */
    Default_Handler,                   /* 66 */
    Default_Handler,                   /* 67 */
    Default_Handler,                   /* 68 */
    Default_Handler,                   /* 69 */
    Default_Handler,                   /* 70 */
    Default_Handler,                   /* 71 */
    Default_Handler,                   /* 72 */
    Default_Handler,                   /* 73 */
    Default_Handler,                   /* 74 */
    Default_Handler,                   /* 75 */
    Default_Handler,                   /* 76 */
    Default_Handler,                   /* 77 */
    Default_Handler,                   /* 78 */
    Default_Handler,                   /* 79 */
    Default_Handler,                   /* 80 */
    Default_Handler,                   /* 81 */
    Default_Handler,                   /* 82 */
    Default_Handler,                   /* 83 */
    Default_Handler,                   /* 84 */
    Default_Handler,                   /* 85 */
    Default_Handler,                   /* 86 */
    Default_Handler,                   /* 87 */
    Default_Handler,                   /* 88 */
    Default_Handler,                   /* 89 */
    Default_Handler,                   /* 90 */
    Default_Handler,                   /* 91 */
    Default_Handler,                   /* 92 */
    Default_Handler,                   /* 93 */
    Default_Handler,                   /* 94 */
    Default_Handler,                   /* 95 */
    Default_Handler,                   /* 96 */
    Default_Handler,                   /* 97 */
    Default_Handler,                   /* 98 */
    Default_Handler,                   /* 99 */
    Default_Handler,                   /* 100 */
    Default_Handler,                   /* 101 */
    Default_Handler,                   /* 102 */
    Default_Handler,                   /* 103 */
    Default_Handler,                   /* 104 */
    Default_Handler,                   /* 105 */
    Default_Handler,                   /* 106 */
    Default_Handler,                   /* 107 */
    Default_Handler,                   /* 108 */
    Default_Handler,                   /* 109 */
    Default_Handler,                   /* 110 */
    Default_Handler,                   /* 111 */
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

    /* FPU full access, for code built with -mfloat-abi=hard */
    *(volatile uint32_t *)0xE000ED88 |= 0xFUL << 20;
    __asm__ volatile ("dsb\n\tisb" ::: "memory");

    /* The boot ROM sets CCR.UNALIGN_TRP; GCC emits unaligned LDR/STR */
    *(volatile uint32_t *)0xE000ED14 &= ~(1UL << 3);

    /* Set Interrupt Vector Table Offset */
    uint32_t *vtor = (uint32_t *)0xE000ED08;
    *vtor = (uint32_t)interrupt_vector_table;

    main();
}
