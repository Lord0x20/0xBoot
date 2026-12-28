#ifndef PCI_H
#define PCI_H

#include "io.h"

#define PCI_ADDR 0xCF8
#define PCI_DATA 0xCFC

static inline u32 pci_addr(u8 dev, u8 fn, u16 reg) {
    return 0x80000000u | ((u32)dev << 11) | ((u32)fn << 8) | (reg & 0xFC);
}

static inline u32 pci_read32(u8 dev, u8 fn, u16 reg) {
    outl(PCI_ADDR, pci_addr(dev, fn, reg));
    return inl(PCI_DATA);
}

static inline u8 pci_read8(u8 dev, u8 fn, u16 reg) {
    outl(PCI_ADDR, pci_addr(dev, fn, reg));
    return inb(PCI_DATA + (reg & 3));
}

static inline void pci_write8(u8 dev, u8 fn, u16 reg, u8 v) {
    outl(PCI_ADDR, pci_addr(dev, fn, reg));
    outb(PCI_DATA + (reg & 3), v);
}

#endif
