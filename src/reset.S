/* Reset-вектор: CPU стартует c CS.base=0xFFFF0000, EIP=0xFFF0.
 * 16 байт до конца образа — только near jmp назад, в окно 0xFFFF0000.
 * _start16 теперь на 0xFFFFF000: 0xFFF3 + 0xF00D = 0x1F000 -> wrap -> EIP 0xF000.
 */
.section .reset, "ax"
.code16

.globl _reset
_reset:
    .byte 0xE9
    .word 0xF00D
    .space 13, 0x90
