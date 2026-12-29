#ifndef CB_PCI_OPS_H
#define CB_PCI_OPS_H

#include <types.h>
#include "pci.h"        /* наш src/pci.h: dev/fn/reg через 0xCF8/0xCFC */

typedef u32 pci_devfn_t;

/* coreboot-кодировка devfn: (dev << 3) | fn; шина всегда 0 (как в raminit) */
#define PCI_DEV(bus, dev, fn) ((((bus) & 0xFF) << 8) | (((dev) & 0x1F) << 3) | ((fn) & 7))

static inline u32 pci_read_config32(pci_devfn_t dev, u16 where) {
    return pci_read32((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where);
}
static inline u16 pci_read_config16(pci_devfn_t dev, u16 where) {
    return pci_read16((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where);
}
static inline u8 pci_read_config8(pci_devfn_t dev, u16 where) {
    return pci_read8((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where);
}
static inline void pci_write_config32(pci_devfn_t dev, u16 where, u32 v) {
    pci_write32((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where, v);
}
static inline void pci_write_config16(pci_devfn_t dev, u16 where, u16 v) {
    pci_write16((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where, v);
}
static inline void pci_write_config8(pci_devfn_t dev, u16 where, u8 v) {
    pci_write8((u8)((dev >> 3) & 0x1F), (u8)(dev & 7), where, v);
}
static inline void pci_or_config32(pci_devfn_t dev, u16 where, u32 orv) {
    pci_write_config32(dev, where, pci_read_config32(dev, where) | orv);
}
static inline void pci_or_config8(pci_devfn_t dev, u16 where, u8 orv) {
    pci_write_config8(dev, where, (u8)(pci_read_config8(dev, where) | orv));
}
static inline void pci_and_config32(pci_devfn_t dev, u16 where, u32 andv) {
    pci_write_config32(dev, where, pci_read_config32(dev, where) & andv);
}
static inline void pci_and_config8(pci_devfn_t dev, u16 where, u8 andv) {
    pci_write_config8(dev, where, (u8)(pci_read_config8(dev, where) & andv));
}
static inline void pci_update_config8(pci_devfn_t dev, u16 where, u8 mask, u8 orv) {
    pci_write_config8(dev, where, (u8)((pci_read_config8(dev, where) & ~mask) | orv));
}
static inline void pci_update_config32(pci_devfn_t dev, u16 where, u32 mask, u32 orv) {
    pci_write_config32(dev, where, (pci_read_config32(dev, where) & ~mask) | orv);
}

#endif
