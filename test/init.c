/* test/init.c: /init of the test initramfs, proof that we reached userspace.
 * raw syscalls: ioperm, mount devtmpfs, dump /dev/kmsg to debugcon (0xE9),
 * print "userspace ok" and exit qemu (isa-debug-exit 33).
 */
typedef unsigned short u16;
typedef unsigned char u8;

static long sc(long n, long a, long b, long c, long d, long e) {
    long r;
    register long r10 __asm__("r10") = d;
    register long r8 __asm__("r8") = e;
    __asm__ volatile ("syscall"
                      : "=a"(r)
                      : "a"(n), "D"(a), "S"(b), "d"(c), "r"(r10), "r"(r8)
                      : "rcx", "r11", "memory");
    return r;
}

static void outb(u16 port, u8 v) {
    __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(port));
}

static void kmsg_dump(void) {
    /* devtmpfs is not mounted in the initramfs, mount it ourselves */
    sc(165, (long)"devtmpfs", (long)"/dev", (long)"devtmpfs", 0, 0);

    long fd = sc(2, (long)"/dev/kmsg", 0x800 /* O_RDONLY|O_NONBLOCK */, 0, 0, 0);
    if (fd < 0)
        return;

    char buf[1024];
    for (;;) {
        long n = sc(0, fd, (long)buf, sizeof(buf), 0, 0);
        if (n <= 0)
            break;
        for (long i = 0; i < n; i++)
            outb(0xE9, (u8)buf[i]);
    }
    sc(3, fd, 0, 0, 0, 0);
}

void _start(void) {
    sc(173, 0xE9, 1, 1, 0, 0);          /* ioperm(debugcon) */
    sc(173, 0xF4, 1, 1, 0, 0);          /* ioperm(isa-debug-exit) */

    kmsg_dump();

    const char msg[] = "\n0xBoot: userspace ok\n";
    for (const char *p = msg; *p; p++)
        outb(0xE9, (u8)*p);

    outb(0xF4, 0x10);                   /* qemu exits with code 33 */
    for (;;)
        __asm__ volatile ("pause");
}
