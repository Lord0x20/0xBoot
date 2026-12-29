#ifndef CB_CPU_CPU_H
#define CB_CPU_CPU_H

#include <types.h>

struct cpuid_result {
    u32 eax, ebx, ecx, edx;
};

static inline u32 cpuid_eax(u32 a) {
    u32 b, c, d, r;
    __asm__ volatile ("cpuid" : "=a"(r), "=b"(b), "=c"(c), "=d"(d) : "a"(a), "c"(0));
    return r;
}

static inline u32 cpuid_ecx(u32 a) {
    u32 b, c, d, r;
    __asm__ volatile ("cpuid" : "=a"(r), "=b"(b), "=c"(c), "=d"(d) : "a"(a), "c"(0));
    return c;
}

static inline struct cpuid_result cpuid_ext(u32 a, u32 c_in) {
    struct cpuid_result r;
    __asm__ volatile ("cpuid" : "=a"(r.eax), "=b"(r.ebx), "=c"(r.ecx), "=d"(r.edx)
                      : "a"(a), "c"(c_in));
    return r;
}

#endif
