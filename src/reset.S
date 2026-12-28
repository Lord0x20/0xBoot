/* Reset-вектор: CPU стартует c CS.base=0xFFFF0000, EIP=0xFFF0.
 * 16 байт до конца образа — только near jmp назад, в окно 0xFFFF0000.
 * 0xFFF3 + 0x000D = 0x10000 -> wrap -> EIP 0x0000 = 0xFFFF0000.
 */
.section .reset, "ax"
.code16

.globl _reset
_reset:
    .byte 0xE9
    .word 0x000D
    .space 13, 0x90
