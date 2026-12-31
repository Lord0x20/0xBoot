/* Linux entry (64-bit boot protocol).
 * rdi = entry, rsi = boot_params, rdx = gdtr (10 bytes)
 * kernel wants: 64-bit mode + paging, CS=0x10 code64, DS/ES/SS=0x18, cli.
 */
.section .text.64, "ax"
.code64

.globl linux_enter
linux_enter:
    cli
    lgdt (%rdx)

    pushq $0x10
    leaq 1f(%rip), %rax
    pushq %rax
    lretq

1:  movw $0x18, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs
    jmp *%rdi
