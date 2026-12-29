/* QEMU-селитест: в q35 EEPROM на 0x50 пустая, поэтому кладём туда
 * синтетический SPD (4 ГБ SO-DIMM DDR3L-1600 2R x8) и гоняем весь путь:
 * smbus -> spd_read -> decode -> план -> memtest.
 * собирается только с -DSELFTEST (make test), в обычную прошивку не входит.
 */
#ifdef SELFTEST

#include "selftest.h"
#include "dbg.h"
#include "spd.h"
#include "dram.h"
#include "memtest.h"
#include "pch.h"
#include "board.h"
#include "e820.h"
#include "acpi.h"
#include "ahci.h"
#include "fat.h"
#include "reboot.h"
#include "util.h"
#include "raminit_calc.h"
#include "spd_vec.h"        /* build/spd_vec.h: векторы из test/spd (hex) */

static void ok(int *fails, int cond, const char *what) {
    dbg_puts("  ");
    dbg_puts(what);
    dbg_puts(cond ? ": ok\n" : ": FAIL\n");
    if (!cond)
        (*fails)++;
}

/* молчит, если сошлось; при расхождении печатает какое поле */
static int eq(const char *what, u32 got, u32 want) {
    if (got == want)
        return 0;
    dbg_puts("    ");
    dbg_puts(what);
    dbg_puts(": 0x");
    dbg_hex(got);
    dbg_puts(" != 0x");
    dbg_hex(want);
    dbg_puts("\n");
    return 1;
}

/* профили из реальных логов coreboot (tools/mkvectors.py) + 1 синтетический */
struct spd_exp {
    const u8 *raw;
    const char *label;
    u32 size_mb;
    u8 ranks, width, row_bits, col_bits;
    u16 cas;
    u32 tck, taa, twr, trcd, trrd, trp, tras, trc, trfc, twtr, trtp, tfaw;
    u32 plan_mts;
    u8 plan_cl;
};

static const struct spd_exp spd_exps[] = {
    { spd_4gb_2r, "4GB 2R (реальный лог)", 4096, 2, 8, 15, 10, 0xFE,
      320, 3360, 3840, 3360, 1536, 3360, 8960, 12320, 40960, 1920, 1920, 7680, 1600, 11 },
    { spd_8gb_2r, "8GB 2R (реальный лог)", 8192, 2, 8, 16, 10, 0xFC,
      320, 3360, 3840, 3360, 1536, 3360, 8960, 12320, 66560, 1920, 1920, 7680, 1600, 11 },
    { spd_4gb_1r, "4GB 1R (синтетика)", 4096, 1, 8, 16, 10, 0xFF,
      320, 3520, 3840, 3520, 1536, 3520, 8960, 12320, 66560, 1920, 1920, 7680, 1600, 11 },
};

void selftest(struct smbus *s) {
    u8 raw[256];
    struct dimm d = {0};
    int fails = 0;

    dbg_puts("== selftest\n");

    ok(&fails, smbus_read_byte(s, 0x60, 0) < 0, "no-dev err");

    /* транспорт: кладём вектор 4gb-2r в эмулируемый EEPROM и читаем назад */
    u32 bad = 0;
    for (u32 i = 0; i < 256; i++)
        bad += smbus_write_byte(s, 0x50, (u8)i, spd_4gb_2r[i]) != 0;
    ok(&fails, bad == 0, "spd write");

    bad = spd_read(s, 0x50, raw, sizeof(raw)) != 0;
    for (u32 i = 0; i < 256 && !bad; i++)
        bad += raw[i] != spd_4gb_2r[i];
    ok(&fails, bad == 0, "spd read");

    /* декодер + план на векторах */
    for (u32 i = 0; i < sizeof(spd_exps) / sizeof(spd_exps[0]); i++) {
        const struct spd_exp *v = &spd_exps[i];
        struct dram_plan p = {0, 0};
        int okd = spd_decode(v->raw, &d) == 0;
        int miss = !okd;
        if (okd)
            dram_plan_get(&d, &p);
        if (okd) {
#define EQ(f) miss |= eq(#f, d.f, v->f)
            EQ(size_mb); EQ(ranks); EQ(width); EQ(row_bits); EQ(col_bits);
            EQ(cas); EQ(tck); EQ(taa); EQ(twr); EQ(trcd); EQ(trrd); EQ(trp);
            EQ(tras); EQ(trc); EQ(trfc); EQ(twtr); EQ(trtp); EQ(tfaw);
#undef EQ
            miss |= eq("plan.mts", p.mts, v->plan_mts);
            miss |= eq("plan.cl", p.cl, v->plan_cl);
        }
        ok(&fails, !miss, v->label);
    }

    memcpy(raw, spd_4gb_2r, 256);
    raw[5] ^= 0x01;
    ok(&fails, spd_decode(raw, &d) == -2, "crc ловит битфлип");

    memcpy(raw, spd_4gb_2r, 256);
    raw[11] = 0;                        /* MTB divisor 0 при валидном CRC */
    u16 crc = spd_crc16(raw, 117);
    raw[126] = (u8)crc;
    raw[127] = (u8)(crc >> 8);
    ok(&fails, spd_decode(raw, &d) == -3, "нулевой MTB");

    /* регистровая модель таймингов MC: 8GB 2R -> регистры == лог coreboot 4.0-6522 */
    {
        struct dimm dv = {0};
        struct ram_calc rc = {0};
        int okc = spd_decode(spd_8gb_2r, &dv) == 0;
        if (okc) {
            struct dram_plan pv;
            dram_plan_get(&dv, &pv);
            ram_calc_init(&rc, &dv, 1, ram_tck_for_mts(pv.mts));
            okc = ram_calc_timings(&rc) == 0;
        }
        ok(&fails, okc &&
                   rc.cas == 11 && rc.cwl == 8 &&
                   rc.trcd == 11 && rc.trp == 11 && rc.tras == 28 && rc.twr == 12 &&
                   rc.tfaw == 24 && rc.trrd == 5 && rc.trtp == 6 && rc.twtr == 6 &&
                   rc.trfc == 208 &&
                   rc.reg_dbp == 0x001C8BBBu && rc.reg_rap == 0xCC186465u &&
                   rc.reg_rftp == 0x6CD01860u && rc.reg_srftp == 0x41F88200u,
           "ramcalc 8GB: циклы + regs == лог 4.0-6522");
    }
    {
        struct dimm dv = {0};
        struct ram_calc rc = {0};
        int okc = spd_decode(spd_4gb_2r, &dv) == 0;
        if (okc) {
            struct dram_plan pv;
            dram_plan_get(&dv, &pv);
            ram_calc_init(&rc, &dv, 1, ram_tck_for_mts(pv.mts));
            okc = ram_calc_timings(&rc) == 0;
        }
        ok(&fails, okc && rc.trfc == 128 && rc.reg_rftp == 0x6C801860u &&
                   rc.reg_dbp == 0x001C8BBBu,
           "ramcalc 4GB: tRFC 128 + rftp");
    }

    ok(&fails, memtest(0x400000, 0x100000) == 0, "memtest 1M");

    /* board: q35 */
    ok(&fails, streq(board.name, "q35"), "board q35");
    ok(&fails, board_ram_top() == (128u << 20), "board_ram_top 128M (q35)");
    ok(&fails, board.log_flash == 0, "board: spi-лога нет");

    /* pch: ecam + hpet + pm */
    ok(&fails, pch_ecam() == 0xE0000000ull, "ecam 0xE0000000");
    u32 ecam_vd = *(volatile u32 *)(unsigned long)(0xE0000000u + (31u << 15) + (2u << 12));
    ok(&fails, (ecam_vd & 0xFFFF) == 0x8086, "ecam видит ahci (8086)");

    board_init();
    u32 hpet_id = *(volatile u32 *)(unsigned long)HPET_BASE;
    ok(&fails, hpet_id != 0 && hpet_id != 0xFFFFFFFFu, "hpet отвечает");

    ok(&fails, (inw(PCH_PMBASE + 4) & 1) != 0, "pm: SCI_EN взведён");
    acpi_build();
    int nt = acpi_verify();
    ok(&fails, nt == 4, "acpi: 4 таблицы (MADT/MCFG/HPET/FADT), csum, fadt->dsdt/facs");

    /* e820: qemu -m 128M, 0x3F1000 — reserved под ACPI-таблицы */
    struct e820_entry map[8];
    u32 ne = (u32)board_e820(map, 8);
    ok(&fails, ne == 5 &&
               map[2].type == E820_USABLE && map[2].base == 0x100000 &&
               map[2].len == 0x2F0000 &&
               map[3].type == E820_RESERVED && map[3].base == 0x3F0000 &&
               map[4].type == E820_USABLE && map[4].base == 0x3F1000 &&
               map[4].base + map[4].len == board_ram_top(),
       "e820: 5 записей, ACPI reserved");
    ok(&fails, e820_top_low(map, ne) == board_ram_top(),
       "e820: top из карты == board_ram_top");

    /* e820 ivb: 2×8GB как в логе coreboot, 4+4GB, малая память */
    struct e820_entry mi[8];
    struct ivb_mem mm;
    u32 ni = e820_ivb(mi, 8, 16384);
    ok(&fails, ni == 7 &&
               mi[4].type == E820_USABLE && mi[4].base == 0x3F1000 &&
               mi[4].base + mi[4].len == 0xC0000000ull &&
               mi[5].type == E820_RESERVED && mi[5].base == 0xC0000000ull &&
               mi[5].len == (42ull << 20) &&
               mi[6].type == E820_USABLE && mi[6].base == 0x100000000ull &&
               mi[6].len == (13238ull << 20) &&
               mi[4].base + mi[4].len + mi[5].len == 0xC2A00000ull &&
               mi[6].base + mi[6].len == 0x43B600000ull,
       "e820 ivb 2x8GB: TOLUD 0xc2a00000, above 13238M (лог)");
    ok(&fails, e820_top_low(mi, ni) == 0xC0000000u, "e820 ivb: top 3G из карты");

    e820_ivb_layout(8192, &mm);
    ok(&fails, mm.usable_low_end == 0xC0000000ull &&
               mm.stolen == (42ull << 20) && mm.above4g == (5046ull << 20),
       "e820 ivb 4+4GB: 3G low + 42M дыра + 5046M above");
    e820_ivb_layout(2048, &mm);
    ok(&fails, mm.usable_low_end == (2006ull << 20) &&
               mm.above4g == 0,
       "e820 ivb 2GB: всё ниже 4G, без above");

    /* ahci: диск из build/disk.img */
    struct ahci a;
    u8 id[512];
    ok(&fails, ahci_init(&a) == 0 && a.port != 0xFF, "ahci: порт с диском");
    ok(&fails, ahci_identify(&a, id) == 0, "ahci: identify");

    /* fat32: MBR + файлы */
    struct fat f;
    u32 kc, ksz, ic, isz;
    ok(&fails, fat_init(&f, &a) == 0, "fat32 init");
    ok(&fails, fat_find(&f, "BZIMAGE", &kc, &ksz) == 0 && ksz > (1u << 20),
       "BZIMAGE найден");
    u8 hb[0x300];
    ok(&fails, fat_read(&f, kc, 0, hb, sizeof(hb)) == 0 &&
               hb[0x202] == 'H' && hb[0x203] == 'd' &&
               hb[0x204] == 'r' && hb[0x205] == 'S',
       "bzImage HdrS");
    ok(&fails, (hb[0x236] & 1) != 0, "xloadflags: 64-bit entry");
    u8 tail[16];
    ok(&fails, fat_read(&f, kc, ksz - 16, tail, 16) == 0,
       "bzImage хвост (обход цепочки)");
    ok(&fails, fat_find(&f, "INITRD", &ic, &isz) == 0 && isz > 0,
       "INITRD найден");

    if (fails) {
        dbg_puts("== selftest FAIL\n");
        return;
    }
    dbg_puts("== selftest PASS\n");
    dbg_puts("== reboot 0xCF9\n");
    reboot();                   /* qemu с -no-reboot выйдет; в make test ждём rc 0 */
}

#endif
