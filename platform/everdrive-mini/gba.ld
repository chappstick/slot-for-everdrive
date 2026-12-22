/* SPDX-License-Identifier: GPL-3.0-or-later
   The cartridge bootloader copies only the first 128 KiB of GBAOS.gba (Warp
   Drive's hardware finding). Everything needed to mount the card and fetch
   the rest must precede __tail_lma; the frontend and its artwork follow it.
   Code that runs while a game overwrites PSRAM sits between __iwram_start and
   __phase2_end; build.py rejects any reference from there back to PSRAM. */
OUTPUT_FORMAT("elf32-littlearm", "elf32-bigarm", "elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_start)
MEMORY {
    ewram (rwx) : ORIGIN = 0x02000000, LENGTH = 256K
    iwram (rwx) : ORIGIN = 0x03000000, LENGTH = 32K
    rom   (rx)  : ORIGIN = 0x08000000, LENGTH = 4M
}
SECTIONS {
    .text : {
        KEEP(*(.crt0))
        EXCLUDE_FILE(*cart_io.o *main.o) *(.text .text.*)
        *(.glue_7 .glue_7t .vfp11_veneer .v4_bx)
        EXCLUDE_FILE(*cart_io.o *loader.o *savexfer.o *main.o) *(.rodata .rodata.*)
        *(.init .fini .init_array .fini_array .eh_frame .ARM.exidx*)
        . = ALIGN(4);
    } >rom
    __iwram_lma = .;
    .iwram : AT (__iwram_lma) {
        __iwram_start = .;
        *loader.o(.iwram .iwram.*)
        *savexfer.o(.iwram .iwram.*)
        *cart_io.o(.text .text.* .rodata .rodata.*)
        *loader.o(.rodata .rodata.*)
        *savexfer.o(.rodata .rodata.*)
        . = ALIGN(4);
        __phase2_end = .;
        *(.iwram .iwram.*)
        . = ALIGN(4);
        __iwram_end = .;
    } >iwram
    __data_lma = __iwram_lma + SIZEOF(.iwram);
    .data : AT (__data_lma) {
        __data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        __data_end = .;
    } >ewram
    __tail_lma = __data_lma + SIZEOF(.data);
    .tail __tail_lma : {
        *main.o(.text .text.* .rodata .rodata.*)
        . = ALIGN(4);
    }
    .ibss (NOLOAD) : {
        __ibss_start = .;
        *main.o(.bss .bss.*)
        *input.o(.bss .bss.*)
        *interrupt.o(.bss .bss.*)
        . = ALIGN(4);
        __ibss_end = .;
    } >iwram
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss .bss.* COMMON .sbss .sbss.*)
        . = ALIGN(4);
        __bss_end = .;
    } >ewram
    __iwram_size = SIZEOF(.iwram);
    __data_size = SIZEOF(.data);
    __ibss_size = __ibss_end - __ibss_start;
    __bss_size = __bss_end - __bss_start;
    ASSERT(__tail_lma <= 0x08020000, "boot part exceeds the 128 KiB the bootloader copies")
    ASSERT(__ibss_end <= 0x03006000, "IWRAM leaves too little stack")
    ASSERT(__bss_end <= 0x02040000, "EWRAM overflow")
}
