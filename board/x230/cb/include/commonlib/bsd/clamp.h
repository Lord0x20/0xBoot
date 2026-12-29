#ifndef CB_CLAMP_H
#define CB_CLAMP_H

#include <types.h>
#include <commonlib/helpers.h>

static inline u32 clamp_u32(u32 lo, u32 v, u32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline u64 clamp_u64(u64 lo, u64 v, u64 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

#endif
