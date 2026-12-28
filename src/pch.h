#ifndef PCH_H
#define PCH_H

#include "io.h"

#define HPET_BASE 0xFED00000ul

u32 pch_rcba(void);            /* RCBA base, LPC 0:31.0 cfg 0xF0 */
u64 pch_ecam(void);            /* PCIEXBAR: включает ECAM на 0xE0000000 */
void pch_hpet_enable(void);    /* HPET на 0xFED00000 + счётчик */

#endif
