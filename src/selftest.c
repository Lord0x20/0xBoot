/* QEMU-селитeст: в q35 EEPROM на 0x50 пустая, поэтому кладём туда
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

static void ok(int *fails, int cond, const char *what) {
    dbg_puts("  ");
    dbg_puts(what);
    dbg_puts(cond ? ": ok\n" : ": FAIL\n");
    if (!cond)
        (*fails)++;
}

static void build_spd(u8 *s) {
    for (int i = 0; i < 256; i++)
        s[i] = 0;

    s[0] = 0x92;
    s[1] = 0x12;
    s[2] = 0x0b;                    /* ddr3 */
    s[3] = 0x03;                    /* so-dimm */
    s[4] = 0x03;                    /* 2Gb чипы, 8 банков */
    s[5] = (3 << 3) | 1;            /* row 15, col 10 */
    s[6] = 0x02;                    /* 1.35V */
    s[7] = (1 << 3) | 1;            /* 2 ранка, x8 */
    s[8] = 0x03;                    /* шина 64 */
    s[10] = 1;
    s[11] = 8;                      /* MTB 1/8 ns */
    s[12] = 10;                     /* tCKmin 1.25 ns */
    s[14] = 0xfc;                   /* CL6..CL11 */
    s[16] = 110;                    /* tAA 13.75 ns */
    s[17] = 120;                    /* tWR 15 ns */
    s[18] = 110;                    /* tRCD */
    s[19] = 48;                     /* tRRD 6 ns */
    s[20] = 110;                    /* tRP */
    s[21] = 0x11;
    s[22] = 0x18;
    s[23] = 0x81;                   /* tRAS 35, tRC 48.125 ns */
    s[24] = 0x20;
    s[25] = 0x08;                   /* tRFC 260 ns */
    s[26] = 60;
    s[27] = 60;                     /* tWTR, tRTP 7.5 ns */
    s[28] = 0x00;
    s[29] = 0xf0;                   /* tFAW 30 ns */

    u16 crc = spd_crc16(s, 117);
    s[126] = (u8)crc;
    s[127] = (u8)(crc >> 8);
}

void selftest(struct smbus *s) {
    u8 spd[256], raw[256];
    struct dimm d;
    struct dram_plan p;
    int fails = 0;

    dbg_puts("== selftest\n");

    ok(&fails, smbus_read_byte(s, 0x60, 0) < 0, "no-dev err");

    build_spd(spd);
    u32 bad = 0;
    for (u32 i = 0; i < 256; i++)
        bad += smbus_write_byte(s, 0x50, (u8)i, spd[i]) != 0;
    ok(&fails, bad == 0, "spd write");

    bad = spd_read(s, 0x50, raw) != 0;
    for (u32 i = 0; i < 256 && !bad; i++)
        bad += raw[i] != spd[i];
    ok(&fails, bad == 0, "spd read");

    ok(&fails, spd_decode(raw, &d) == 0, "decode");
    ok(&fails, d.size_mb == 4096, "4096 MB");
    ok(&fails, d.ranks == 2 && d.width == 8, "2R x8");
    ok(&fails, d.tck == 320, "tCK 1.25ns");
    ok(&fails, d.taa == 3520, "tAA 13.75ns");

    dram_plan_get(&d, &p);
    ok(&fails, p.mts == 1600 && p.cl == 11, "plan 1600 cl11");

    raw[5] ^= 0x01;
    ok(&fails, spd_decode(raw, &d) == -2, "crc ловит битфлип");

    ok(&fails, memtest(0x400000, 0x100000) == 0, "memtest 1M");

    /* board: q35 */
    ok(&fails, board.name[0] == 'q' && board.name[1] == '3' &&
               board.name[2] == '5' && board.name[3] == 0, "board q35");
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
    u32 ne = e820_build(map, 8, board_ram_top(), board_ram_above4g());
    ok(&fails, ne == 5 &&
               map[2].type == E820_USABLE && map[2].base == 0x100000 &&
               map[2].len == 0x2F0000 &&
               map[3].type == E820_RESERVED && map[3].base == 0x3F0000 &&
               map[4].type == E820_USABLE && map[4].base == 0x3F1000 &&
               map[4].base + map[4].len == board_ram_top(),
       "e820: 5 записей, ACPI reserved");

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
