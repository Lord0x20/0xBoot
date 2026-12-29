/* Cache-as-RAM (только BOARD=x230).
 * Механизм как в coreboot cpu/intel/car/non-evict/cache_as_ram.S:
 *   MTRR0 = WB на 0xFEF00000..0xFEF7FFFF (CAR-окно 512K),
 *   MTRR1 = WRPROT на флэш 0xFFC00000..0xFFFFFFFF (XIP-код),
 *   def type = UC + MTRR enable; CR0.CD=0,NW=0; прогрев по dword в каждой
 *   64-байтной линии; MSR 0x2e0 (no-eviction) биты 0|1.
 * board_car_setup вызывается из _start32 (32-bit, без пейджинга, без стека) и
 * заканчивает прыжком на _start32_cont. Стек после него — CAR top (0xFEF80000).
 *
 * board_pre_main/x230_leave_car — 64-bit: raminit, потом выключить CAR
 * (no-evict=0, MTRR0=0, invd), включить MTRR2 WB на 0..2M (стек), пересесть на
 * стек 0x200000 и прыгнуть на _post_car (там зовётся main).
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
    /* MTRRdefType = 0 (выключены, тип UC) */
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

    /* все переменные MTRR = 0 (cap.eax[7:0] пар) */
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

    /* mask_hi: (1 << (phys_bits - 32)) - 1 из CPUID 0x80000008 */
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

    /* MTRR1: флэш, WRPROT */
    movl $0x202, %ecx
    movl $(FLASH_BASE | 5), %eax
    xorl %edx, %edx
    wrmsr
    movl $0x203, %ecx
    movl $FLASH_MASK, %eax
    movl %esi, %edx
    wrmsr

    /* MTRRdefType: enable, тип по умолчанию UC */
    movl $MTRR_DEF_TYPE, %ecx
    movl $0x800, %eax
    xorl %edx, %edx
    wrmsr

    /* включить кэш: CR0.CD=0,NW=0 (reset ставит их в 1), invd */
    movl %cr0, %eax
    andl $0x9FFFFFFF, %eax
    invd
    movl %eax, %cr0

    /* coreboot-овский трюк: CD=1 -> invd -> CD=0 */
    movl %cr0, %eax
    orl $0x40000000, %eax
    movl %eax, %cr0
    invd
    andl $0x9FFFFFFF, %eax
    movl %eax, %cr0

    /* no-evict on: байт 0|1, бит 1 снять */
    movl $NOEVICT_MSR, %ecx
    rdmsr
    orl $1, %eax
    andl $0xFFFFFFFD, %eax
    wrmsr

    /* прогреть: по dword в каждой 64-байтной линии CAR */
    movl $CAR_BASE, %edi
    movl $(CAR_SIZE / 64), %ecx
    movl $0x12345678, %eax
3:  movl %eax, (%edi)
    addl $64, %edi
    decl %ecx
    jnz 3b

    /* no-evict run: биты 0|1 */
    movl $NOEVICT_MSR, %ecx
    rdmsr
    orl $3, %eax
    wrmsr

    /* обнулить CAR */
    movl $CAR_BASE, %edi
    movl $(CAR_SIZE / 4), %ecx
    cld
    xorl %eax, %eax
    rep stosl

    /* стек в CAR */
    movl $CAR_TOP, %esp
    jmp _start32_cont

.code64

.globl board_pre_main
board_pre_main:
    call x230_raminit
    testl %eax, %eax
    jnz .Lram_bad
    movq $0x200000, %rdi        /* новый стек: DRAM */
    leaq _post_car(%rip), %rsi
    jmp x230_leave_car
.Lram_bad:
    call halt                   /* util.c: cli; hlt навсегда */

/* rdi = новый rsp, rsi = продолжение. Не возвращается. */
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

    /* MTRR2: WB на 0..2M — новый стек 0x200000 (bss в CAR-окне после переезда мёртв) */
    movl $0x204, %ecx
    movl $6, %eax
    xorl %edx, %edx
    wrmsr
    movl $0x205, %ecx
    movl $(0xFFE00000 | 0x800), %eax
    movl %r10d, %edx
    wrmsr

    /* MTRR0 (CAR) выключить */
    movl $0x201, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
    wrmsr

    /* no-evict выключить */
    movl $NOEVICT_MSR, %ecx
    xorl %eax, %eax
    xorl %edx, %edx
    wrmsr

    invd
    movq %rdi, %rsp
    jmp *%rsi
