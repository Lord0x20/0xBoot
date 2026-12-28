/* 0xBoot — ThinkPad X230 (Ivy Bridge / QM77)
 * 4 МБ образ = верхний BIOS-чип, мапится в 0xFFC00000..0xFFFFFFFF.
 * 0xFFFF0000..0xFFFFFFFF — топовое 64k окно, в нём код и reset.
 */

OUTPUT_FORMAT("elf64-x86-64")
OUTPUT_ARCH(i386:x86-64)

SECTIONS
{
    . = 0xFFFF0000;

    .text : {
        *(.text.16)
        *(.text.32)
        *(.text.64)
        *(.text .text.*)
    }

    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) }

    /* до DRAM init никаких глобалов: .data/.bss лежат в ROM-маппинге */
    .bss : { *(.bss .bss.*) *(COMMON) }
    ASSERT(SIZEOF(.bss) == 0, "глобалы нельзя: только стек и локальные")

    /* GDT в фиксированной точке окна: из real mode её видно только
     * через CS (base 0xFFFF0000) + 16-битный offset. */
    . = 0xFFFFE000;
    .gdt : { KEEP(*(.gdt)) }

    . = 0xFFFFFFF0;
    .reset : { KEEP(*(.reset)) }

    ASSERT(. == 0x100000000, "reset-секция должна заканчиваться ровно на 4G")
    ASSERT(_start16 == 0xFFFF0000, "reset.S хардкодит этот адрес")
    ASSERT(_reset == 0xFFFFFFF0, "reset.S хардкодит этот адрес")
}
