/* PCH minimum (QM77 / 7-series): RCBA, ECAM, HPET.
 * SATA mode (0x90 = 0x0060) lives in ahci.c, SPI in spi.c.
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
    /* same as coreboot on ivy bridge: PCIEXBAR = 0xE0000000, 256M, enable */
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
    (void)*hptc;                /* posted write: read it back */

    volatile u32 *cfg = (volatile u32 *)(unsigned long)(HPET_BASE + 0x10);
    *cfg |= 1u;                 /* HPET main counter enable */
}

void pch_pm_init(void) {
    /* PMBASE 0x600 | enable, ACPI_CTRL.ACPI_EN (bit7), SCI = IRQ9 (bits 2:0 = 0) */
    u32 pm = pci_read32(LPC_DEV, 0, 0x40);
    pm = (pm & ~0xFF80u) | PCH_PMBASE | 1u;
    pci_write32(LPC_DEV, 0, 0x40, pm);

    u8 ac = pci_read8(LPC_DEV, 0, 0x44);
    pci_write8(LPC_DEV, 0, 0x44, (u8)((ac & ~0x07) | 0x80));

    /* SCI_EN: APM_CMD (0xB2) ACPI_ENABLE + direct write, like coreboot pm_init */
    outb(0xB2, 0x02);
    outw(PCH_PMBASE + 4, (u16)(inw(PCH_PMBASE + 4) | 1));
}
