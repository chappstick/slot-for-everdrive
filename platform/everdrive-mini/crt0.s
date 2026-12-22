@ SPDX-License-Identifier: GPL-3.0-or-later
@ Start-up for the slot. advance EverDrive GBA Mini port.
@ Based on Warp Drive's crt0.s, (c) 2026 Sergio Ayala. The 0xC4-0xC9 GPIO
@ window must stay free of code; the image record at 0xF0 is filled in by build.py.
    .section .crt0, "ax"
    .global _start
    .arm
_start:
    b       start
    .space  156
    .ascii  "SLOT ADVANCE"
    .ascii  "SLTM"
    .ascii  "SX"
    .byte   0x96, 0, 0
    .space  7
    .byte   0, 0
    .space  2
    .space  48
    .ascii  "SLIM"                  @ 0xF0 mark
    .word   0                       @ 0xF4 image bytes
    .word   0                       @ 0xF8 CRC32 of 0x100..end
    .word   0
start:                              @ 0x100
    mov     r0, #0x04000000
    mov     r1, #0
    str     r1, [r0, #0x208]        @ interrupts off
    strh    r1, [r0]                @ blank backdrop while loading
    mov     r0, #0x05000000
    strh    r1, [r0]
    mov     r0, #0x12
    msr     cpsr_c, r0
    ldr     sp, =0x03007FA0
    mov     r0, #0x1f
    msr     cpsr_c, r0
    ldr     sp, =0x03007F00
    ldr     r0, =__iwram_lma
    ldr     r1, =__iwram_start
    ldr     r2, =__iwram_size
    bl      copy
    ldr     r0, =__data_lma
    ldr     r1, =__data_start
    ldr     r2, =__data_size
    bl      copy
    ldr     r1, =__ibss_start
    ldr     r2, =__ibss_size
    bl      zero
    ldr     r1, =__bss_start
    ldr     r2, =__bss_size
    bl      zero
    ldr     r0, =boot_main
    bx      r0
copy:
    movs    r2, r2, lsr #2
    bxeq    lr
1:  ldr     r3, [r0], #4
    str     r3, [r1], #4
    subs    r2, r2, #1
    bne     1b
    bx      lr
zero:
    mov     r0, #0
    movs    r2, r2, lsr #2
    bxeq    lr
1:  str     r0, [r1], #4
    subs    r2, r2, #1
    bne     1b
    bx      lr
    .ltorg
