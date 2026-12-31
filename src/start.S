/* real mode -> protected -> long mode, then main().
 * addresses are hardcoded for the top 64k window of the BIOS region (0xFFFF0000..0xFFFFFFFF).
 */

.section .early.16, "ax"
.code16

.globl _start16
_start16:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs

    /* %cs: is the only segment with base 0xFFFF0000 in real mode.
     * 0x66 prefix: 32-bit base in lgdt, otherwise it gets cut to 24 bits.
     * subtract the window base: the operand has to be a 16-bit offset. */
    lgdtl %cs:(gdt_desc - 0xFFFF0000)

    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0

    ljmpl $0x08, $_start32

.section .early.32, "ax"
.code32

_start32:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs

#ifdef BOARD_CAR
    /* board with no RAM at reset: cache-as-RAM (MTRR+no-evict), stack in CAR.
     * board_car_setup does not return, it jumps to _start32_cont. */
    jmp board_car_setup
.globl _start32_cont
_start32_cont:
#else
    movl $0x200000, %esp        /* stack in RAM: .data sits in the ROM mapping */
#endif

    movl %cr4, %eax
    orl $0x620, %eax            /* PAE + OSFXSR + OSXMMEXCPT: gcc emits SSE */
    movl %eax, %cr4

    movl $pt_pml4, %eax
    movl %eax, %cr3

    movl $0xC0000080, %ecx      /* EFER */
    rdmsr
    orl $0x100, %eax            /* LME */
    wrmsr

    movl %cr0, %eax
    orl $0x80000000, %eax       /* PG, with LME this is long mode */
    movl %eax, %cr0

    ljmp $0x18, $_start64

.section .text.64, "ax"
.code64

_start64:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs

#ifdef BOARD_CAR
    /* stack already exists: CAR (from board_car_setup). raminit + move to the
     * DRAM stack (0x200000) -> jump to _post_car on the new stack. */
    jmp board_pre_main
.globl _post_car
_post_car:
#else
    movq $0x200000, %rsp
#endif
    xorq %rbp, %rbp
    call main

1:  cli
    hlt
    jmp 1b

.section .gdt, "a"
.balign 16

gdt:
    .quad 0
    .quad 0x00CF9A000000FFFF    /* 08: code32 */
    .quad 0x00CF92000000FFFF    /* 10: data */
    .quad 0x00AF9A000000FFFF    /* 18: code64 */
gdt_end:

gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt

.section .data
.balign 16

/* PML4 -> PDPT -> 4 x PD, 2M pages, identity 0..4G.
 * no 1G pages: qemu64 has no pdpe1gb. */
.balign 4096
pt_pml4:
    .quad pt_pdpt + 3
    .zero 511 * 8

pt_pdpt:
    .quad pt_pd0 + 3
    .quad pt_pd1 + 3
    .quad pt_pd2 + 3
    .quad pt_pd3 + 3
    .zero 508 * 8

.macro pd_table base
    .set a, \base
    .rept 512
    .quad a | 0x83
    .set a, a + 0x200000
    .endr
.endm

pt_pd0: pd_table 0x00000000
pt_pd1: pd_table 0x40000000
pt_pd2: pd_table 0x80000000
pt_pd3: pd_table 0xC0000000
