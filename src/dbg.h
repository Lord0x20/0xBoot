#ifndef DBG_H
#define DBG_H

#include "io.h"

void dbg_putc(char c);
void dbg_puts(const char *s);
void dbg_hex(u32 v);
void dbg_hex64(u64 v);
void dbg_dec(u32 v);

#endif
