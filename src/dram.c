/* SPD scan and frequency/CL plan. Ivy Bridge raminit lives in board/<name> (coreboot port). */
#include "dram.h"
#include "dbg.h"

/* 1/256 ns; nothing above 1600, mobile Ivy Bridge won't go faster */
static const struct {
    u32 mts, tck;
} speeds[] = {
    { 1600, 320 }, { 1333, 384 }, { 1066, 480 }, { 800, 640 },
};

void dram_plan_get(const struct dimm *d, struct dram_plan *p) {
    p->mts = 0;
    p->cl = 0;

    for (u32 i = 0; i < sizeof(speeds) / sizeof(speeds[0]); i++) {
        if (speeds[i].tck < d->tck)
            continue;
        for (u32 cl = 4; cl <= 18; cl++) {
            if (!(d->cas & (1u << (cl - 4))))
                continue;
            if (cl * speeds[i].tck < d->taa)
                continue;
            p->mts = speeds[i].mts;
            p->cl = (u8)cl;
            return;
        }
    }
}

static void put_ns(u32 v) {
    dbg_dec(v >> 8);
    dbg_putc('.');
    u32 f = ((v & 0xFF) * 1000) >> 8;
    dbg_putc((char)('0' + f / 100));
    dbg_putc((char)('0' + (f / 10) % 10));
    dbg_putc((char)('0' + f % 10));
}

int dram_scan(struct smbus *s) {
    int n = 0;

    for (u32 i = 0; i < 2; i++) {
        u8 raw[256];
        struct dimm d;
        struct dram_plan p;

        dbg_puts("dimm");
        dbg_dec(i);
        dbg_puts(": ");

        if (spd_read(s, (u8)(0x50 + i), raw, sizeof(raw))) {
            dbg_puts("i2c error\n");
            continue;
        }
        int r = spd_decode(raw, &d);
        if (r) {
            if (r == -1) {
                dbg_puts("not ddr3 (");
                dbg_hex(raw[2]);
                dbg_puts(")\n");
            } else {
                dbg_puts(r == -2 ? "bad crc\n" : "bad spd\n");
            }
            continue;
        }

        dram_plan_get(&d, &p);
        dbg_dec(d.size_mb);
        dbg_puts(" MB ");
        dbg_dec(d.ranks);
        dbg_puts("R x");
        dbg_dec(d.width);
        dbg_puts(" ddr3-");
        dbg_dec(p.mts);
        dbg_puts(" cl");
        dbg_dec(p.cl);
        dbg_puts("\n  tCK ");
        put_ns(d.tck);
        dbg_puts(" tAA ");
        put_ns(d.taa);
        dbg_puts(" tRCD ");
        put_ns(d.trcd);
        dbg_puts(" tRP ");
        put_ns(d.trp);
        dbg_puts(" tRAS ");
        put_ns(d.tras);
        dbg_puts(" tRFC ");
        put_ns(d.trfc);
        dbg_puts("\n");
        n++;
    }
    return n;
}
