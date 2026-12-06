/* startup.c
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

extern uint32_t _sbss;
extern uint32_t _ebss;
extern void main(void);

void Reset_Handler(void);

/* Entry on core 0 in SVC mode with the MMU and caches off, as QEMU leaves
 * it: set the stack, then go to C. */
__asm__(
    "    .section .text.boot, \"ax\"\n"
    "    .global _start\n"
    "_start:\n"
    "    ldr sp, =_estack\n"
    "    bl Reset_Handler\n"
    "1:  wfi\n"
    "    b 1b\n"
);

void Reset_Handler(void)
{
    uint32_t *p;

    for (p = &_sbss; p < &_ebss; p++) {
        *p = 0;
    }

    main();
}
