/* PCH SATA (0:31.2) в AHCI-режиме: один порт, IDENTIFY и READ DMA EXT.
 * scratch в RAM: CLB 0x3E0000 (1K), FIS 0x3E0400 (256), CT 0x3E0500 (128).
 */
#include "ahci.h"
#include "pci.h"
#include "dbg.h"
#include "util.h"

#define AHCI_DEV  31
#define AHCI_FN   2
#define CFG_BAR5  0x24
#define ABAR_ADDR 0xF0000000ul

#define AHCI_CLB 0x3E0000ul
#define AHCI_FB  0x3E0400ul
#define AHCI_CT  0x3E0500ul

#define H_CAP 0x00
#define H_GHC 0x04
#define H_PI  0x0C

#define P_CLB  0x00
#define P_CLBU 0x04
#define P_FB   0x08
#define P_FBU  0x0C
#define P_IS   0x10
#define P_CMD  0x18
#define P_TFD  0x20
#define P_SSTS 0x28
#define P_SERR 0x30
#define P_CI   0x38

#define CMD_ST  0x00000001u
#define CMD_FRE 0x00000010u
#define CMD_CR  0x00008000u
#define CMD_FR  0x00004000u

#define IS_DHRS 0x00000001u
#define IS_TFES 0x40000000u

#define TFD_ERR 0x01
#define TFD_DF  0x20
#define TFD_RDY 0x40
#define TFD_BSY 0x80

static u32 r32(struct ahci *a, u32 off) { return *(volatile u32 *)(a->bar + off); }
static void w32(struct ahci *a, u32 off, u32 v) { *(volatile u32 *)(a->bar + off) = v; }
static u32 pr(struct ahci *a, u8 p, u32 reg) { return r32(a, 0x100u + p * 0x80u + reg); }
static void pw(struct ahci *a, u8 p, u32 reg, u32 v) { w32(a, 0x100u + p * 0x80u + reg, v); }

static int port_start(struct ahci *a, u8 p) {
    u32 cmd = pr(a, p, P_CMD);

    if (cmd & (CMD_ST | CMD_FRE)) {
        pw(a, p, P_CMD, cmd & ~(CMD_ST | CMD_FRE));
        for (u32 t = 1000000; t; t--)
            if (!(pr(a, p, P_CMD) & (CMD_ST | CMD_FRE | CMD_CR | CMD_FR)))
                break;
    }
    pw(a, p, P_IS, 0xFFFFFFFFu);
    pw(a, p, P_SERR, 0xFFFFFFFFu);

    pw(a, p, P_CLB, AHCI_CLB);
    pw(a, p, P_CLBU, 0);
    pw(a, p, P_FB, AHCI_FB);
    pw(a, p, P_FBU, 0);

    cmd = pr(a, p, P_CMD) & ~(CMD_ST | CMD_FRE);
    pw(a, p, P_CMD, cmd | CMD_FRE);
    for (u32 t = 1000000; t; t--)
        if (pr(a, p, P_CMD) & CMD_FR)
            break;

    pw(a, p, P_CMD, pr(a, p, P_CMD) | CMD_FRE | CMD_ST);
    for (u32 t = 1000000; t; t--)
        if (pr(a, p, P_CMD) & CMD_CR)
            return 0;
    return -1;
}

int ahci_init(struct ahci *a) {
    if ((pci_read32(AHCI_DEV, AHCI_FN, 0) & 0xFFFF) == 0xFFFF)
        return -1;

    /* SATA mode = AHCI (0x0060), как в coreboot sata_enable() */
    pci_write16(AHCI_DEV, AHCI_FN, 0x90, 0x0060);

    u32 bar = pci_read32(AHCI_DEV, AHCI_FN, CFG_BAR5) & ~0xFu;
    if (!bar) {
        bar = ABAR_ADDR;
        pci_write32(AHCI_DEV, AHCI_FN, CFG_BAR5, bar);
    }
    a->bar = (volatile u8 *)(unsigned long)bar;

    u16 pc = pci_read16(AHCI_DEV, AHCI_FN, 0x04);
    pci_write16(AHCI_DEV, AHCI_FN, 0x04, (u16)(pc | 0x06));  /* mem + bus master */

    if (r32(a, H_CAP) == 0xFFFFFFFFu)
        return -1;

    w32(a, H_GHC, r32(a, H_GHC) | 0x80000000u);     /* AE */
    a->pi = r32(a, H_PI);
    a->port = 0xFF;

    for (u8 p = 0; p < 32; p++) {
        if (!(a->pi & (1u << p)))
            continue;
        if ((pr(a, p, P_SSTS) & 0xF) == 3) {        /* DET: связь есть */
            a->port = p;
            break;
        }
    }
    if (a->port != 0xFF)
        return port_start(a, a->port);
    return 0;
}

/* одна команда: FIS 20 байт, один PRDT, ждём D2H FIS */
static int port_cmd(struct ahci *a, const u8 fis[20], void *buf, u32 bytes, int write) {
    u8 *clb = (u8 *)(unsigned long)AHCI_CLB;
    u8 *ct = (u8 *)(unsigned long)AHCI_CT;
    u8 *fb = (u8 *)(unsigned long)AHCI_FB;
    u8 p = a->port;

    memset(clb, 0, 32);
    memset(ct, 0, 128);
    memcpy(ct, fis, 20);

    /* PRDT[0] по смещению 0x80 в command table */
    *(volatile u32 *)(unsigned long)(ct + 0x80) = (u32)(unsigned long)buf;
    *(volatile u32 *)(unsigned long)(ct + 0x84) = 0;
    *(volatile u32 *)(unsigned long)(ct + 0x88) = 0;
    *(volatile u32 *)(unsigned long)(ct + 0x8C) = bytes - 1;

    *(volatile u32 *)(unsigned long)clb = (1u << 16) | (write ? (1u << 6) : 0) | 5;
    *(volatile u32 *)(unsigned long)(clb + 4) = 0;
    *(volatile u32 *)(unsigned long)(clb + 8) = AHCI_CT;
    *(volatile u32 *)(unsigned long)(clb + 12) = 0;

    pw(a, p, P_IS, 0xFFFFFFFFu);
    pw(a, p, P_CI, 1);

    u32 t = 10000000;
    u8 status = 0;
    for (;;) {
        u32 is = pr(a, p, P_IS);
        if (is) {
            pw(a, p, P_IS, is);
            if (is & IS_TFES)
                return -1;
            if (is & IS_DHRS) {
                status = fb[0x40 + 2];
                break;
            }
        }
        if (!--t)
            return -2;
    }

    if (status & (TFD_ERR | TFD_DF | TFD_BSY))
        return -3;
    if (!(status & TFD_RDY))
        return -4;
    return 0;
}

int ahci_identify(struct ahci *a, u8 *buf) {
    u8 fis[20];

    if (a->port == 0xFF)
        return -1;
    memset(fis, 0, 20);
    fis[0] = 0x27;              /* H2D register FIS */
    fis[1] = 0x80;              /* C=1 */
    fis[2] = 0xEC;              /* IDENTIFY DEVICE */
    return port_cmd(a, fis, buf, 512, 0);
}

int ahci_read(struct ahci *a, u64 lba, u32 count, void *buf) {
    u8 fis[20];

    if (a->port == 0xFF)
        return -1;
    memset(fis, 0, 20);
    fis[0] = 0x27;
    fis[1] = 0x80;
    fis[2] = 0x25;              /* READ DMA EXT */
    fis[4] = (u8)lba;
    fis[5] = (u8)(lba >> 8);
    fis[6] = (u8)(lba >> 16);
    fis[7] = 0x40;              /* LBA */
    fis[8] = (u8)(lba >> 24);
    fis[9] = (u8)(lba >> 32);
    fis[10] = (u8)(lba >> 40);
    fis[12] = (u8)count;
    fis[13] = (u8)(count >> 8);
    return port_cmd(a, fis, buf, count * 512, 0);
}
