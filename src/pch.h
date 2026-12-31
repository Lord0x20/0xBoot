#ifndef PCH_H
#define PCH_H

#include "io.h"

#define HPET_BASE   0xFED00000ul
#define PCH_PMBASE  0x600u

u32 pch_rcba(void);            /* RCBA base, LPC 0:31.0 cfg 0xF0 */
u64 pch_ecam(void);            /* PCIEXBAR: turns ECAM on at 0xE0000000 */
void pch_hpet_enable(void);    /* HPET at 0xFED00000 + counter on */
void pch_pm_init(void);        /* PMBASE 0x600 + ACPI mode (SCI_EN) */

#endif
