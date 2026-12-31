/* Reset vector: CPU starts at CS.base=0xFFFF0000, EIP=0xFFF0.
 * only 16 bytes before the end of the image, so a near jmp back into the
 * 0xFFFF0000 window is all we get. _start16 sits at 0xFFFFF000 now:
 * 0xFFF3 + 0xF00D = 0x1F000 -> wrap -> EIP 0xF000.
 */
.section .reset, "ax"
.code16

.globl _reset
_reset:
    .byte 0xE9
    .word 0xF00D
    .space 13, 0x90
