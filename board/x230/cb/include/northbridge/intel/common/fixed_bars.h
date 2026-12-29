/* Шим northbridge/intel/common/fixed_bars.h для сборки BOARD=x230.
 * Фиксированные базы SNB/IVB (как в coreboot Kconfig: MCHBAR 0xfed10000,
 * DMIBAR 0xfed18000, EPBAR 0xfed19000). */
#ifndef CB_FIXED_BARS_H
#define CB_FIXED_BARS_H

#include <device/mmio.h>
#include <stdint.h>

#define CB_MCHBAR 0xfed10000u
#define CB_DMIBAR 0xfed18000u
#define CB_EPBAR  0xfed19000u

static __always_inline u8  mchbar_read8(uintptr_t off)  { return read8p(CB_MCHBAR + off); }
static __always_inline u16 mchbar_read16(uintptr_t off) { return read16p(CB_MCHBAR + off); }
static __always_inline u32 mchbar_read32(uintptr_t off) { return read32p(CB_MCHBAR + off); }
static __always_inline void mchbar_write8(uintptr_t off, u8 v)   { write8p(CB_MCHBAR + off, v); }
static __always_inline void mchbar_write16(uintptr_t off, u16 v) { write16p(CB_MCHBAR + off, v); }
static __always_inline void mchbar_write32(uintptr_t off, u32 v) { write32p(CB_MCHBAR + off, v); }
static __always_inline void mchbar_clrsetbits8(uintptr_t off, u8 c, u8 s)  { clrsetbits8((void *)(CB_MCHBAR + off), c, s); }
static __always_inline void mchbar_clrsetbits16(uintptr_t off, u16 c, u16 s) { clrsetbits16((void *)(CB_MCHBAR + off), c, s); }
static __always_inline void mchbar_clrsetbits32(uintptr_t off, u32 c, u32 s) { clrsetbits32((void *)(CB_MCHBAR + off), c, s); }
#define mchbar_setbits32(a, s) mchbar_clrsetbits32((a), 0, (s))
#define mchbar_clrbits32(a, c) mchbar_clrsetbits32((a), (c), 0)
#define mchbar_setbits8(a, s)  mchbar_clrsetbits8((a), 0, (s))
#define mchbar_clrbits8(a, c)  mchbar_clrsetbits8((a), (c), 0)

static __always_inline u8  dmibar_read8(uintptr_t off)  { return read8p(CB_DMIBAR + off); }
static __always_inline u16 dmibar_read16(uintptr_t off) { return read16p(CB_DMIBAR + off); }
static __always_inline u32 dmibar_read32(uintptr_t off) { return read32p(CB_DMIBAR + off); }
static __always_inline void dmibar_write8(uintptr_t off, u8 v)   { write8p(CB_DMIBAR + off, v); }
static __always_inline void dmibar_write16(uintptr_t off, u16 v) { write16p(CB_DMIBAR + off, v); }
static __always_inline void dmibar_write32(uintptr_t off, u32 v) { write32p(CB_DMIBAR + off, v); }
static __always_inline void dmibar_clrsetbits8(uintptr_t off, u8 c, u8 s)    { clrsetbits8((void *)(CB_DMIBAR + off), c, s); }
static __always_inline void dmibar_clrsetbits16(uintptr_t off, u16 c, u16 s) { clrsetbits16((void *)(CB_DMIBAR + off), c, s); }
static __always_inline void dmibar_clrsetbits32(uintptr_t off, u32 c, u32 s) { clrsetbits32((void *)(CB_DMIBAR + off), c, s); }
#define dmibar_setbits8(a, s)  dmibar_clrsetbits8((a), 0, (s))
#define dmibar_clrbits8(a, c)  dmibar_clrsetbits8((a), (c), 0)
#define dmibar_setbits16(a, s) dmibar_clrsetbits16((a), 0, (s))
#define dmibar_clrbits16(a, c) dmibar_clrsetbits16((a), (c), 0)
#define dmibar_setbits32(a, s) dmibar_clrsetbits32((a), 0, (s))
#define dmibar_clrbits32(a, c) dmibar_clrsetbits32((a), (c), 0)

static __always_inline u8  epbar_read8(uintptr_t off)  { return read8p(CB_EPBAR + off); }
static __always_inline u16 epbar_read16(uintptr_t off) { return read16p(CB_EPBAR + off); }
static __always_inline u32 epbar_read32(uintptr_t off) { return read32p(CB_EPBAR + off); }
static __always_inline void epbar_write8(uintptr_t off, u8 v)   { write8p(CB_EPBAR + off, v); }
static __always_inline void epbar_write16(uintptr_t off, u16 v) { write16p(CB_EPBAR + off, v); }
static __always_inline void epbar_write32(uintptr_t off, u32 v) { write32p(CB_EPBAR + off, v); }
static __always_inline void epbar_clrsetbits8(uintptr_t off, u8 c, u8 s)    { clrsetbits8((void *)(CB_EPBAR + off), c, s); }
static __always_inline void epbar_clrsetbits16(uintptr_t off, u16 c, u16 s) { clrsetbits16((void *)(CB_EPBAR + off), c, s); }
static __always_inline void epbar_clrsetbits32(uintptr_t off, u32 c, u32 s) { clrsetbits32((void *)(CB_EPBAR + off), c, s); }
#define epbar_setbits8(a, s)  epbar_clrsetbits8((a), 0, (s))
#define epbar_clrbits8(a, c)  epbar_clrsetbits8((a), (c), 0)
#define epbar_setbits16(a, s) epbar_clrsetbits16((a), 0, (s))
#define epbar_clrbits16(a, c) epbar_clrsetbits16((a), (c), 0)
#define epbar_setbits32(a, s) epbar_clrsetbits32((a), 0, (s))
#define epbar_clrbits32(a, c) epbar_clrsetbits32((a), (c), 0)

#endif
