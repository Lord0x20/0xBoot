/* 0xBoot — ThinkPad X230 (Ivy Bridge / QM77)
 * 4 МБ образ = верхний BIOS-чип, мапится в 0xFFC00000..0xFFFFFFFF.
 *
 * Раскладка:
 *   0xFFC80000..  код/rodata/data (в 4M образе — offset 0x80000)
 *   0xFEF00000    .bss, NOLOAD (CAR-окно 512K): до x230_leave_car это cache-as-RAM,
 *                 после переезда на DRAM-стек окно мертво; writable-статики,
 *                 которые живут после CAR, в src/ запрещены (tools/test_split.py)
 *   0xFFFFE000    GDT (видна из real mode через CS base 0xFFFF0000)
 *   0xFFFFF000    early-стабы 16/32 бит (в том же 64k окне)
 *   0xFFFFFFF0    reset-вектор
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

    /* writable-статики (ssq_count в raminit_iosav.c, sb_cfg в board/x230/raminit.c):
     * в CAR-окне, живут только до x230_leave_car — после переезда на DRAM-стек
     * окно мертво (MTRR0 off + invd), в main их уже нет */
    .bss 0xFEF00000 (NOLOAD) : {
        *(.bss .bss.*)
        *(COMMON)
    }
    ASSERT(SIZEOF(.bss) <= 0x40000, "bss не влез в CAR-окно")

    . = 0xFFFFE000;
    .gdt : { KEEP(*(.gdt)) }

    . = 0xFFFFF000;
    .early : {
        KEEP(*(.early.16))
        KEEP(*(.early.32))
    }
    ASSERT(. <= 0xFFFFFFF0, "early-стабы не влезли в верхнее 64k окно")

    . = 0xFFFFFFF0;
    .reset : { KEEP(*(.reset)) }

    ASSERT(. == 0x100000000, "reset-секция должна заканчиваться ровно на 4G")
    ASSERT(_start16 == 0xFFFFF000, "reset.S хардкодит этот адрес")
    ASSERT(_reset == 0xFFFFFFF0, "reset.S хардкодит этот адрес")
}
