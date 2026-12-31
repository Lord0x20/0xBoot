/* 0xBoot: ThinkPad X230 (Ivy Bridge / QM77)
 * 4 MB image = top BIOS chip, mapped at 0xFFC00000..0xFFFFFFFF.
 *
 * Layout:
 *   0xFFC80000..  code/rodata/data (offset 0x80000 in the 4M image)
 *   0xFEF00000    .bss, NOLOAD (512K CAR window): cache-as-RAM until x230_leave_car,
 *                 dead after the move to the DRAM stack; writable statics that live
 *                 past CAR are banned in src/ (tools/test_split.py)
 *   0xFFFFE000    GDT (visible from real mode through CS base 0xFFFF0000)
 *   0xFFFFF000    early stubs, 16/32 bit (same 64k window)
 *   0xFFFFFFF0    reset vector
 */

OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)

SECTIONS
{
    . = 0xFFC80000;

    .text : {
        *(.text.64)
        *(.text .text.*)
    }

    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) }

    /* writable statics (ssq_count in raminit_iosav.c, sb_cfg in board/x230/raminit.c):
     * live in the CAR window only until x230_leave_car; after the move to the
     * DRAM stack the window is dead (MTRR0 off + invd), main never sees them */
    .bss 0xFEF00000 (NOLOAD) : {
        *(.bss .bss.*)
        *(COMMON)
    }
    ASSERT(SIZEOF(.bss) <= 0x40000, "bss does not fit in the CAR window")

    . = 0xFFFFE000;
    .gdt : { KEEP(*(.gdt)) }

    . = 0xFFFFF000;
    .early : {
        KEEP(*(.early.16))
        KEEP(*(.early.32))
    }
    ASSERT(. <= 0xFFFFFFF0, "early stubs do not fit in the top 64k window")

    . = 0xFFFFFFF0;
    .reset : { KEEP(*(.reset)) }

    ASSERT(. == 0x100000000, "reset section must end exactly at 4G")
    ASSERT(_start16 == 0xFFFFF000, "reset.S hardcodes this address")
    ASSERT(_reset == 0xFFFFFFF0, "reset.S hardcodes this address")
}
