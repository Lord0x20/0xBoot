#ifndef CB_CPU_MSR_H
#define CB_CPU_MSR_H

#include <types.h>

typedef struct {
    u32 lo;
    u32 hi;
} msr_t;

static inline msr_t rdmsr(u32 msr) {
    msr_t r;
    __asm__ volatile ("rdmsr" : "=a"(r.lo), "=d"(r.hi) : "c"(msr));
    return r;
}

static inline void wrmsr(u32 msr, msr_t v) {
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(v.lo), "d"(v.hi));
}

#endif
