/* 0xBoot — ThinkPad X230 (Ivy Bridge / QM77)
 * 4 МБ образ = верхний BIOS-чип, мапится в 0xFFC00000..0xFFFFFFFF.
 *
 * Раскладка:
 *   0xFFC80000..  основной код/rodata/data (низ 4M региона, с запасом под порт raminit)
 *   0x1F0000      .bss (writable статики: пока фикс. адрес в RAM — стек 0x200000 рядом;
 *                 с CAR в шаге 5b переедет в cache-as-RAM окно)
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

    /* writable-статики (ssq_count в raminit_iosav.c) — в CAR-окне
     * (0xFEF00000, 512K): до DRAM это cache-as-RAM, после переезда на
     * стек DRAM уже не используются (x230_car.S) */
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
