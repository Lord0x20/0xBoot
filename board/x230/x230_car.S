/* Cache-as-RAM (BOARD=x230 only).
 * Same mechanism as coreboot cpu/intel/car/non-evict/cache_as_ram.S:
 *   MTRR0 = WB for 0xFEF00000..0xFEF7FFFF (512K CAR window),
 *   MTRR1 = WRPROT for flash 0xFFC00000..0xFFFFFFFF (XIP code),
 *   def type = UC + MTRR enable; CR0.CD=0,NW=0; touch one dword per 64-byte
 *   line; MSR 0x2e0 (no-eviction) bits 0|1.
 * board_car_setup is called from _start32 (32-bit, no paging, no stack) and
 * finishes with a jump to _start32_cont. The stack after it is CAR top (0xFEF80000).
 *
 * board_pre_main/x230_leave_car are 64-bit: raminit, then CAR off
 * (no-evict=0, MTRR0=0, invd), MTRR2 WB for 0..2M (stack), switch to the
 * 0x200000 stack and jump to _post_car (main is called there).
 */
#define MTRR_CAP        0xfe
#define MTRR_DEF_TYPE   0x2ff
#define NOEVICT_MSR     0x2e0

#define CAR_BASE        0xFEF00000
#define CAR_SIZE        0x80000
#define CAR_TOP         0xFEF80000
#define CAR_MASK        (0xFFF80000 | 0x800)   /* ~(512K-1) | VALID */
#define FLASH_BASE      0xFFC00000
#define FLASH_MASK      (0xFFC00000 | 0x800)   /* 4M | VALID */

.section .text, "ax"
.code32

.globl board_car_setup
board_car_setup:
    /* MTRRdefType = 0 (disabled, UC default) */
    movl $MTRR_DEF_TYPE, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
    wrmsr

    /* fixed MTRR = 0: 0x250, 0x258, 0x259, 0x268..0x26f */
    xorl %eax, %eax
    xorl %edx, %edx
    movl $0x250, %ecx
    wrmsr
    movl $0x258, %ecx
    wrmsr
    movl $0x259, %ecx
    wrmsr
    movl $0x268, %ecx
1:  wrmsr
    incl %ecx
    cmpl $0x270, %ecx
    jb 1b

    /* zero all variable MTRRs (cap.eax[7:0] pairs) */
    movl $MTRR_CAP, %ecx
    rdmsr
    andl $0xff, %eax
    shll $1, %eax
    movl %eax, %edi
    movl $0x200, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
2:  wrmsr
    incl %ecx
    decl %edi
    jnz 2b

    /* mask_hi: (1 << (phys_bits - 32)) - 1 from CPUID 0x80000008 */
    movl $0x80000008, %eax
    cpuid
    movzbl %al, %ecx
    subl $32, %ecx
    movl $1, %edx
    shll %cl, %edx
    decl %edx
    movl %edx, %esi

    /* MTRR0: CAR, WB */
    movl $0x200, %ecx
    movl $(CAR_BASE | 6), %eax
    xorl %edx, %edx
    wrmsr
    movl $0x201, %ecx
    movl $CAR_MASK, %eax
    movl %esi, %edx
    wrmsr

    /* MTRR1: flash, WRPROT */
    movl $0x202, %ecx
    movl $(FLASH_BASE | 5), %eax
    xorl %edx, %edx
    wrmsr
    movl $0x203, %ecx
    movl $FLASH_MASK, %eax
    movl %esi, %edx
    wrmsr

    /* MTRRdefType: enable, default type UC */
    movl $MTRR_DEF_TYPE, %ecx
    movl $0x800, %eax
    xorl %edx, %edx
    wrmsr

    /* enable the cache: CR0.CD=0,NW=0 (reset sets both), invd */
    movl %cr0, %eax
    andl $0x9FFFFFFF, %eax
    invd
    movl %eax, %cr0

    /* coreboot trick: CD=1 -> invd -> CD=0 */
    movl %cr0, %eax
    orl $0x40000000, %eax
    movl %eax, %cr0
    invd
    andl $0x9FFFFFFF, %eax
    movl %eax, %cr0

    /* no-evict on: set bit 0, clear bit 1 */
    movl $NOEVICT_MSR, %ecx
    rdmsr
    orl $1, %eax
    andl $0xFFFFFFFD, %eax
    wrmsr

    /* warm up: one dword per 64-byte CAR line */
    movl $CAR_BASE, %edi
    movl $(CAR_SIZE / 64), %ecx
    movl $0x12345678, %eax
3:  movl %eax, (%edi)
    addl $64, %edi
    decl %ecx
    jnz 3b

    /* no-evict run: bits 0|1 */
    movl $NOEVICT_MSR, %ecx
    rdmsr
    orl $3, %eax
    wrmsr

    /* zero CAR */
    movl $CAR_BASE, %edi
    movl $(CAR_SIZE / 4), %ecx
    cld
    xorl %eax, %eax
    rep stosl

    /* stack in CAR */
    movl $CAR_TOP, %esp
    jmp _start32_cont

.code64

.globl board_pre_main
board_pre_main:
    call x230_raminit
    testl %eax, %eax
    jnz .Lram_bad
    movq $0x200000, %rdi        /* new stack: DRAM */
    leaq _post_car(%rip), %rsi
    jmp x230_leave_car
.Lram_bad:
    call halt                   /* util.c: cli; hlt forever */

/* rdi = new rsp, rsi = continuation. never returns. */
.globl x230_leave_car
x230_leave_car:
    /* mask_hi */
    movl $0x80000008, %eax
    cpuid
    movzbl %al, %ecx
    subl $32, %ecx
    movl $1, %r10d
    shll %cl, %r10d
    decl %r10d

    /* MTRR2: WB for 0..2M, the new 0x200000 stack (bss in the CAR window is dead after the move) */
    movl $0x204, %ecx
    movl $6, %eax
    xorl %edx, %edx
    wrmsr
    movl $0x205, %ecx
    movl $(0xFFE00000 | 0x800), %eax
    movl %r10d, %edx
    wrmsr

    /* MTRR0 (CAR) off */
    movl $0x201, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
    wrmsr

    /* no-evict off */
    movl $NOEVICT_MSR, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
    wrmsr

    invd
    movq %rdi, %rsp
    jmp *%rsi
