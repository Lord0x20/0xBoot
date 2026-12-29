#ifndef CB_ARCH_CPU_H
#define CB_ARCH_CPU_H

#include <cpu/cpu.h>

static inline u32 cpu_get_cpuid(void) {
    return cpuid_eax(1);
}

#endif
