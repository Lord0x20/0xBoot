#ifndef LE_H
#define LE_H

#include "io.h"

/* little-endian доступ к сырым байтам: DSDT/ACPI, FAT, bzImage */
static inline u16 rd16le(const void *p) {
    const u8 *b = p;
    return (u16)(b[0] | (b[1] << 8));
}

static inline u32 rd32le(const void *p) {
    const u8 *b = p;
    return (u32)b[0] | ((u32)b[1] << 8) |
           ((u32)b[2] << 16) | ((u32)b[3] << 24);
}

static inline u64 rd64le(const void *p) {
    return (u64)rd32le(p) | ((u64)rd32le((const u8 *)p + 4) << 32);
}

static inline void wr16le(void *p, u16 v) {
    u8 *b = p;
    b[0] = (u8)v;
    b[1] = (u8)(v >> 8);
}

static inline void wr32le(void *p, u32 v) {
    u8 *b = p;
    b[0] = (u8)v;
    b[1] = (u8)(v >> 8);
    b[2] = (u8)(v >> 16);
    b[3] = (u8)(v >> 24);
}

static inline void wr64le(void *p, u64 v) {
    wr32le(p, (u32)v);
    wr32le((u8 *)p + 4, (u32)(v >> 32));
}

#endif
