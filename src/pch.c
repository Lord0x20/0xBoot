/* Минимум по PCH (QM77 / 7-series): RCBA, ECAM, HPET.
 * SATA mode (0x90 = 0x0060) живёт в ahci.c, SPI — в spi.c.
 */
#include "pch.h"
#include "pci.h"

#define LPC_DEV  31
#define RCBA_CFG 0xF0
#define HPTC     0x3404         /* RCBA+HPTC: bit7 = HPET address enable */

u32 pch_rcba(void) {
    return pci_read32(LPC_DEV, 0, RCBA_CFG) & 0xFFFFC000u;
}

u64 pch_ecam(void) {
    /* как coreboot на ivy bridge: PCIEXBAR = 0xE0000000, 256M, enable */
    pci_write32(0, 0, 0x60, 0xE0000000u | 1);
    pci_write32(0, 0, 0x64, 0);
    return 0xE0000000ull;
}

void pch_hpet_enable(void) {
    volatile u32 *hptc = (volatile u32 *)(unsigned long)(pch_rcba() + HPTC);
    u32 v = *hptc;

    v &= ~3u;
    v |= 1u << 7;
    *hptc = v;
    (void)*hptc;                /* posted write: перечитать */

    volatile u32 *cfg = (volatile u32 *)(unsigned long)(HPET_BASE + 0x10);
    *cfg |= 1u;                 /* HPET main counter enable */
}
