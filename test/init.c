/* test/init.c — /init тестового initramfs: доказать, что мы в userspace.
 * без libc: ioperm() на 0xE9/0xF4, печать в debugcon, выход из qemu (33).
 */
typedef unsigned short u16;
typedef unsigned char u8;

static long sys3(long n, long a, long b, long c) {
    long r;
    __asm__ volatile ("syscall"
                      : "=a"(r)
                      : "a"(n), "D"(a), "S"(b), "d"(c)
                      : "rcx", "r11", "memory");
    return r;
}

static void outb(u16 port, u8 v) {
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(port));
}

void _start(void) {
    sys3(173, 0xE9, 1, 1);      /* ioperm(debugcon) */
    sys3(173, 0xF4, 1, 1);      /* ioperm(isa-debug-exit) */

    const char msg[] = "\n0xBoot: userspace ok\n";
    for (const char *p = msg; *p; p++)
        outb(0xE9, (u8)*p);

    outb(0xF4, 0x10);           /* qemu выйдет с кодом 33 */
    for (;;)
        __asm__ volatile ("pause");
}
