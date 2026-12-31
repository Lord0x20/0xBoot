/* PCH SPI, hardware sequencing. Flash is addressed linearly across both chips:
 * 8 MB bottom (0x000000-0x7FFFFF) + 4 MB top (0x800000-0xBFFFFF).
 * offsets and bits: ICH9/7-series SPI, checked against coreboot common/spi.c.
 */
#include "spi.h"
#include "pci.h"
#include "pch.h"

#define LPC_DEV     31
#define LPC_BCNT    0xDC
#define SPIBAR_OFF  0x3800
#define BCNT_BIOSWE 0x01
#define BCNT_BLE    0x02
#define BCNT_SMMBWP 0x20

#define R_HSFS   0x04
#define R_HSFC   0x06
#define R_FADDR  0x08
#define R_FDATA  0x10
#define R_FDOC   0xB0
#define R_FDOD   0xB4

#define HSFS_FDONE 0x0001
#define HSFS_FCERR 0x0002
#define HSFS_FDV   0x4000

#define HSFC_FGO      0x0001
#define HSFC_CYCLE(x) ((u16)((x) << 1))
#define HSFC_RD       0
#define HSFC_WR       2
#define HSFC_ERASE    3
#define HSFC_FDBC(n)  ((u16)(((n) - 1) << 8))
#define HSFC_CLR      (HSFC_CYCLE(3) | HSFC_FDBC(64))

static u16 rd16(struct spi *s, u32 off) { return *(volatile u16 *)(s->bar + off); }
static void wr16(struct spi *s, u32 off, u16 v) { *(volatile u16 *)(s->bar + off) = v; }
static u32 rd32(struct spi *s, u32 off) { return *(volatile u32 *)(s->bar + off); }
static void wr32(struct spi *s, u32 off, u32 v) { *(volatile u32 *)(s->bar + off) = v; }

static void clear_status(struct spi *s) {
    wr16(s, R_HSFS, rd16(s, R_HSFS));   /* w1c: FDONE, FCERR, AEL */
}

static int wait_done(struct spi *s) {
    u32 t = 4000000;
    u16 st;

    do {
        st = rd16(s, R_HSFS);
        if (st & (HSFS_FDONE | HSFS_FCERR))
            break;
    } while (--t);

    wr16(s, R_HSFS, st);
    return (t && !(st & HSFS_FCERR)) ? 0 : -1;
}

static void set_addr(struct spi *s, u32 addr) {
    u32 old = rd32(s, R_FADDR) & ~0x01FFFFFFu;
    wr32(s, R_FADDR, old | (addr & 0x01FFFFFFu));
}

static void pull_data(struct spi *s, u8 *buf, u32 n) {
    u32 w = 0;
    for (u32 i = 0; i < n; i++) {
        if ((i & 3) == 0)
            w = rd32(s, R_FDATA + i);
        buf[i] = (u8)(w >> ((i & 3) * 8));
    }
}

static void push_data(struct spi *s, const u8 *buf, u32 n) {
    u32 w = 0;
    for (u32 i = 0; i < n; i++) {
        w |= (u32)buf[i] << ((i & 3) * 8);
        if ((i & 3) == 3) {
            wr32(s, R_FDATA + i - 3, w);
            w = 0;
        }
    }
    if (n & 3)
        wr32(s, R_FDATA + (n & ~3u), w);
}

/* chunk: 64 bytes max, never crossing a 256-byte boundary, like coreboot */
static u32 chunk(u32 addr, u32 len) {
    u32 n = len > 64 ? 64 : len;
    if (n > 256 - (addr & 0xFF))
        n = 256 - (addr & 0xFF);
    return n;
}

int spi_read(struct spi *s, u32 addr, void *buf, u32 len) {
    u8 *p = buf;

    while (len) {
        u32 n = chunk(addr, len);
        clear_status(s);
        set_addr(s, addr);
        u16 c = (u16)(rd16(s, R_HSFC) & ~HSFC_CLR);
        c |= HSFC_CYCLE(HSFC_RD) | HSFC_FDBC(n) | HSFC_FGO;
        wr16(s, R_HSFC, c);
        if (wait_done(s))
            return -1;
        pull_data(s, p, n);
        p += n;
        addr += n;
        len -= n;
    }
    return 0;
}

int spi_write(struct spi *s, u32 addr, const void *buf, u32 len) {
    const u8 *p = buf;

    while (len) {
        u32 n = chunk(addr, len);
        clear_status(s);
        set_addr(s, addr);
        push_data(s, p, n);
        u16 c = (u16)(rd16(s, R_HSFC) & ~HSFC_CLR);
        c |= HSFC_CYCLE(HSFC_WR) | HSFC_FDBC(n) | HSFC_FGO;
        wr16(s, R_HSFC, c);
        if (wait_done(s))
            return -1;
        p += n;
        addr += n;
        len -= n;
    }
    return 0;
}

int spi_erase_4k(struct spi *s, u32 addr) {
    clear_status(s);
    set_addr(s, addr);
    u16 c = (u16)(rd16(s, R_HSFC) & ~HSFC_CYCLE(3));
    c |= HSFC_CYCLE(HSFC_ERASE) | HSFC_FGO;
    wr16(s, R_HSFC, c);
    return wait_done(s);
}

int spi_init(struct spi *s) {
    u32 base = pch_rcba();

    s->bar = 0;
    s->size = 0;
    if (!base || base == 0xFFFFC000u)
        return -1;

    s->bar = (volatile u8 *)(unsigned long)(base + SPIBAR_OFF);

    u16 hsfs = rd16(s, R_HSFS);
    if (!(hsfs & HSFS_FDV))
        return -1;

    /* flash size: FLCOMP, plus the second chip if FLMAP0[9:8] says so */
    wr32(s, R_FDOC, 4);
    u32 flmap0 = rd32(s, R_FDOD);
    wr32(s, R_FDOC, 0x1000);
    u32 flcomp = rd32(s, R_FDOD);
    if (flcomp == 0xFFFFFFFFu)
        return -1;

    s->size = 1u << (19 + (flcomp & 7));
    if ((flmap0 >> 8) & 3)
        s->size += 1u << (19 + ((flcomp >> 3) & 7));

    /* allow host writes to the BIOS region: BIOSWE=1, clear BLE and SMM_BWP */
    u8 bc = pci_read8(LPC_DEV, 0, LPC_BCNT);
    bc = (u8)((bc & ~(BCNT_BLE | BCNT_SMMBWP)) | BCNT_BIOSWE);
    pci_write8(LPC_DEV, 0, LPC_BCNT, bc);

    /* sanity: read our own top bytes over SPI and compare with the mapping */
    u8 v[4];
    volatile u8 *mapped = (volatile u8 *)0xFFFFFFF0UL;
    if (spi_read(s, s->size - 16, v, 4))
        return -1;
    for (int i = 0; i < 4; i++)
        if (v[i] != mapped[i])
            return -1;

    return 0;
}
