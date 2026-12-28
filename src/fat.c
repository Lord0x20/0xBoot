#include "fat.h"
#include "util.h"

static u16 g16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

static u32 g32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static int rd_sector(struct fat *f, u32 lba, void *buf) {
    return ahci_read(f->a, lba, 1, buf);
}

int fat_init(struct fat *f, struct ahci *a) {
    u8 mbr[512];
    u8 bs[512];

    f->a = a;
    f->cache_lba = 0xFFFFFFFFu;

    if (rd_sector(f, 0, mbr))
        return -1;
    if (mbr[510] != 0x55 || mbr[511] != 0xAA)
        return -1;

    u8 *pe = mbr + 0x1BE;
    u8 type = pe[4];
    u32 lba = g32(pe + 8);
    if ((type != 0x0B && type != 0x0C) || !lba)
        return -1;

    if (rd_sector(f, lba, bs))
        return -1;
    if (bs[510] != 0x55 || bs[511] != 0xAA)
        return -1;
    if (bs[0x52] != 'F' || bs[0x53] != 'A' || bs[0x54] != 'T' ||
        bs[0x55] != '3' || bs[0x56] != '2')
        return -1;

    f->part_lba = lba;
    f->bps = g16(bs + 0x0B);
    f->spc = bs[0x0D];
    u32 reserved = g16(bs + 0x0E);
    u32 nfats = bs[0x10];
    f->fat_sz = g32(bs + 0x24);
    f->root = g32(bs + 0x2C);

    if (f->bps != 512 || !f->spc || !f->fat_sz || f->root < 2)
        return -1;

    f->fat_lba = lba + reserved;
    f->data_lba = f->fat_lba + nfats * f->fat_sz;
    return 0;
}

static u32 fat_next(struct fat *f, u32 c) {
    u32 lba = f->fat_lba + c / 128;
    u32 off = (c % 128) * 4;

    if (f->cache_lba != lba) {
        if (rd_sector(f, lba, f->cache))
            return 0x0FFFFFFFu;
        f->cache_lba = lba;
    }
    return g32(f->cache + off) & 0x0FFFFFFFu;
}

static void name83(const char *s, u8 out[11]) {
    u32 o = 0;

    memset(out, ' ', 11);
    while (*s && *s != '.' && o < 8)
        out[o++] = (u8)*s++;
    while (*s && *s != '.')
        s++;
    if (*s == '.') {
        s++;
        o = 8;
        while (*s && o < 11)
            out[o++] = (u8)*s++;
    }
}

int fat_find(struct fat *f, const char *name, u32 *cluster, u32 *size) {
    u8 want[11];
    u8 sec[512];
    u32 c;

    name83(name, want);
    c = f->root;

    for (u32 guard = 0; guard < 65536; guard++) {
        if (c < 2 || c >= 0x0FFFFFF8u)
            break;
        u32 lba = f->data_lba + (c - 2) * f->spc;
        for (u32 s = 0; s < f->spc; s++) {
            if (rd_sector(f, lba + s, sec))
                return -1;
            for (u32 o = 0; o < 512; o += 32) {
                u8 *e = sec + o;
                if (e[0] == 0)
                    return -1;
                if (e[0] == 0xE5)
                    continue;
                if ((e[11] & 0x3F) == 0x0F)     /* LFN */
                    continue;
                if (e[11] & 0x10)               /* каталог */
                    continue;
                int eq = 1;
                for (int k = 0; k < 11; k++) {
                    if (e[k] != want[k]) {
                        eq = 0;
                        break;
                    }
                }
                if (!eq)
                    continue;
                *cluster = ((u32)g16(e + 0x14) << 16) | g16(e + 0x1A);
                *size = g32(e + 0x1C);
                return 0;
            }
        }
        c = fat_next(f, c);
    }
    return -1;
}

int fat_read(struct fat *f, u32 c, u32 off, void *buf, u32 len) {
    u8 *p = buf;
    u32 csize = f->spc * 512;

    while (off >= csize) {
        c = fat_next(f, c);
        if (c < 2 || c >= 0x0FFFFFF8u)
            return -1;
        off -= csize;
    }

    u32 cur = off;
    while (len) {
        if (c < 2 || c >= 0x0FFFFFF8u)
            return -1;
        u32 lba = f->data_lba + (c - 2) * f->spc;
        u32 avail = csize - cur;
        u32 n = len < avail ? len : avail;

        while (n) {
            u32 sec = lba + cur / 512;
            u32 so = cur & 511;
            if (so || n < 512) {
                u8 tmp[512];
                if (rd_sector(f, sec, tmp))
                    return -1;
                u32 k = 512 - so;
                if (k > n)
                    k = n;
                memcpy(p, tmp + so, k);
                p += k;
                cur += k;
                len -= k;
                n -= k;
            } else {
                u32 ns = n >> 9;
                if (ns > 128)
                    ns = 128;
                if (ahci_read(f->a, sec, ns, p))
                    return -1;
                p += ns * 512;
                cur += ns * 512;
                len -= ns * 512;
                n -= ns * 512;
            }
        }
        if (!len)
            break;
        c = fat_next(f, c);
        cur = 0;
    }
    return 0;
}
