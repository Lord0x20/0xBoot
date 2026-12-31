#ifndef CB_DEVICE_MMIO_H
#define CB_DEVICE_MMIO_H

#include <types.h>
#include <commonlib/helpers.h>

/* like coreboot: the *p variants take an integer address (uintptr_t), the plain ones a pointer */
static inline u8  read8p(uintptr_t a)  { return *(volatile u8 *)a; }
static inline u16 read16p(uintptr_t a) { return *(volatile u16 *)a; }
static inline u32 read32p(uintptr_t a) { return *(volatile u32 *)a; }
static inline u64 read64p(uintptr_t a) { return *(volatile u64 *)a; }
static inline void write8p(uintptr_t a, u8 v)   { *(volatile u8 *)a = v; }
static inline void write16p(uintptr_t a, u16 v) { *(volatile u16 *)a = v; }
static inline void write32p(uintptr_t a, u32 v) { *(volatile u32 *)a = v; }
static inline void write64p(uintptr_t a, u64 v) { *(volatile u64 *)a = v; }

static inline u8  read8(const volatile void *a)  { return *(const volatile u8 *)a; }
static inline u16 read16(const volatile void *a) { return *(const volatile u16 *)a; }
static inline u32 read32(const volatile void *a) { return *(const volatile u32 *)a; }
static inline u64 read64(const volatile void *a) { return *(const volatile u64 *)a; }
static inline void write8(volatile void *a, u8 v)   { *(volatile u8 *)a = v; }
static inline void write16(volatile void *a, u16 v) { *(volatile u16 *)a = v; }
static inline void write32(volatile void *a, u32 v) { *(volatile u32 *)a = v; }
static inline void write64(volatile void *a, u64 v) { *(volatile u64 *)a = v; }

static inline u32 clrsetbits32(void *addr, u32 clear, u32 set) {
    u32 v = (read32(addr) & ~clear) | set;
    write32(addr, v);
    return v;
}
static inline u16 clrsetbits16(void *addr, u16 clear, u16 set) {
    u16 v = (u16)((read16(addr) & ~clear) | set);
    write16(addr, v);
    return v;
}
static inline u8 clrsetbits8(void *addr, u8 clear, u8 set) {
    u8 v = (u8)((read8(addr) & ~clear) | set);
    write8(addr, v);
    return v;
}

#define setbits32(a, s) clrsetbits32((a), 0, (s))
#define clrbits32(a, c) clrsetbits32((a), (c), 0)
#define setbits16(a, s) clrsetbits16((a), 0, (s))
#define clrbits16(a, c) clrsetbits16((a), (c), 0)
#define setbits8(a, s)  clrsetbits8((a), 0, (s))
#define clrbits8(a, c)  clrsetbits8((a), (c), 0)

#endif
