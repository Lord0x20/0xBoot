/* Порт native raminit (Ivy Bridge) из coreboot для X230.
 * Ядро порта — board/x230/cb/ (raminit_common.c, raminit_native.c, raminit_iosav.c,
 * raminit_shared.c, raminit_tables.c, ddr3.c — взяты из coreboot main, GPL-2.0).
 * Здесь клей: фиксированные BAR-ы, GGC, ME UMA, чтение SPD через наш SMBus,
 * dram_find_spds_ddr3/reinit_ctrl (адаптировано из coreboot raminit.c),
 * die / udelay / config_of_soc / get_platform_type.
 *
 * Статус: собирается (make BOARD=x230); на железе НЕ проверено.
 * Полный набор шагов coreboot romstage: early_pch_init (+ SMBus), systemagent_early_init,
 * BAR-ы/графика, ME UMA, wait_txt_clear, early_pch_init_native/early_init_dmi/
 * early_thermal_init, SPD -> dram_find_spds_ddr3 -> try_init_dram_ddr3, хвост.
 * CAR и переезд стека — в board/x230/x230_car.S (шаг 5b).
 */
#include "board.h"
#include "../cb/raminit_common.h"
#include "../cb/sandybridge.h"
#include "../cb/me.h"
#include "../cb/pch.h"
#include "../cb/chip.h"

#include <delay.h>
#include <device/device.h>
#include <device/pci_ops.h>
#include <southbridge/intel/common/pmbase.h>
#include <static.h>
#include <cpu/x86/msr.h>
#include <string.h>

#include "smbus.h"
#include "spi.h"
#include "log.h"
#include "dbg.h"

#define HOST_BRIDGE PCI_DEV(0, 0, 0)
#define PCH_ME_DEV  PCI_DEV(0, 0x16, 0)

/* та же раскладка SPD-адресов, что в coreboot devicetree x230:
 * 0x50 = ch0 slot0, 0x51 = ch1 slot0 */
static const struct northbridge_intel_sandybridge_config x230_cfg = {
    .max_mem_clock_mhz = 800,          /* DDR3-1600 (coreboot: max_ddr3_freq 1600) */
    .spd_addresses = { 0x50, 0, 0x51, 0 },
};

const struct northbridge_intel_sandybridge_config *config_of_soc(void) {
    return &x230_cfg;
}

enum platform_type get_platform_type(void) {
    return PLATFORM_MOBILE;
}

void die(const char *msg) {
    dbg_puts("raminit DIE: ");
    dbg_puts(msg);
    dbg_puts("\n");
    for (;;)
        __asm__ volatile ("cli; hlt");
}

void system_reset(void) {
    outb(0xCF9, 0x06);
    for (;;)
        __asm__ volatile ("cli; hlt");
}

void full_reset(void) {
    system_reset();
}

/* PMBASE-хелперы (адаптировано из coreboot southbridge/intel/common/pmbase.c,
 * путь __SIMPLE_DEVICE__: PMBASE читаем из LPC 0:31.0 каждый раз) */
u16 lpc_get_pmbase(void) {
    return (u16)(pci_read_config16(PCI_DEV(0, 0x1f, 0), 0x40) & 0xfffc);
}

void write_pmbase8(const u8 addr, const u8 val) {
    outb((u16)(lpc_get_pmbase() + addr), val);
}

void write_pmbase16(const u8 addr, const u16 val) {
    outw((u16)(lpc_get_pmbase() + addr), val);
}

void write_pmbase32(const u8 addr, const u32 val) {
    outl((u16)(lpc_get_pmbase() + addr), val);
}

u8 read_pmbase8(const u8 addr) {
    return inb((u16)(lpc_get_pmbase() + addr));
}

u16 read_pmbase16(const u8 addr) {
    return inw((u16)(lpc_get_pmbase() + addr));
}

u32 read_pmbase32(const u8 addr) {
    return inl((u16)(lpc_get_pmbase() + addr));
}

/* нет devicetree: один «включённый» девайс с пустым конфигом southbridge */
static struct southbridge_intel_bd82x6x_config sb_cfg;
static struct device sb_dev = { .enabled = 1, .chip_info = &sb_cfg };

const struct device *pcidev_on_root(u8 dev, u8 fn) {
    (void)dev;
    (void)fn;
    return &sb_dev;
}

/* coreboot common/early_smbus.c: у нас — наш smbus_init (BAR 0x400, HOSTC) */
void enable_smbus(void) {
    struct smbus sm;
    smbus_init(&sm);
}

/* udelay по TSC: частота = max non-turbo ratio (MSR_PLATFORM_INFO 0xCE, биты 15:8) * 100 МГц.
 * на SNB/IVB TSC инвариантен к P-state. без статики: до RAM глобалов нет. */
static inline u64 rdtsc_now(void) {
    u32 lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
}

void udelay(unsigned int usec) {
    msr_t m = rdmsr(0xce);
    u32 mhz = ((m.lo >> 8) & 0xFF) * 100;
    if (!mhz)
        mhz = 1000;
    u64 end = rdtsc_now() + (u64)usec * mhz;
    while ((s64)(rdtsc_now() - end) < 0)
        ;
}

/* как в coreboot early_me.c: ждём ME UMA valid, читаем размер */
int intel_early_me_init(void) {
    union me_uma uma;

    /* coreboot ME_RETRY=100000 x ME_DELAY=10us (~1 c) */
    for (int count = 100000; count > 0; --count) {
        uma.raw = pci_read_config32(PCH_ME_DEV, PCI_ME_UMA);
        if (uma.valid)
            return 0;
        udelay(10);
    }
    return -1;
}

int intel_early_me_uma_size(void) {
    union me_uma uma;

    uma.raw = pci_read_config32(PCH_ME_DEV, PCI_ME_UMA);
    return uma.valid ? (int)uma.size : 0;
}

/* из coreboot raminit.c: ждём, пока TXT освободит регион */
static void wait_txt_clear(void) {
    u32 a, b, c, d;

    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if (!(c & (1 << 6)))                 /* SMX/TXT */
        return;
    if (!(read32p((uintptr_t)0xfed30010) & 1))
        return;
    while (!(read8p((uintptr_t)0xfed40000) & (1 << 7)))
        ;
}

static u32 cpuid_eax1(void) {
    u32 a, b, c, d;
    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    return a;
}

static void read_spd(struct smbus *sm, spd_ddr3_raw_data *spd, u8 addr) {
    for (int j = 0; j < SPD_SIZE_MAX_DDR3; j++)
        (*spd)[j] = (u8)smbus_read_byte(sm, addr, (u8)j);
}

static void disable_channel(ramctr_timing *ctrl, int channel) {
    ctrl->rankmap[channel] = 0;
    memset(&ctrl->rank_mirror[channel][0], 0, sizeof(ctrl->rank_mirror[0]));
    ctrl->channel_size_mb[channel] = 0;
    ctrl->cmd_stretch[channel] = 0;
    ctrl->mad_dimm[channel] = 0;
    memset(&ctrl->timings[channel][0], 0, sizeof(ctrl->timings[0]));
    memset(&ctrl->info.dimm[channel][0], 0, sizeof(ctrl->info.dimm[0]));
}

/* адаптировано из coreboot raminit.c (один-в-один, без MRC/SMBIOS) */
static void reinit_ctrl(ramctr_timing *ctrl, const u32 cpuid) {
    memset(ctrl, 0, sizeof(*ctrl));
    ctrl->cpu = cpuid;
    ctrl->ecc_forced = get_host_ecc_forced();
    ctrl->ecc_supported = ctrl->ecc_forced || get_host_ecc_cap();
}

static void dram_find_spds_ddr3(spd_ddr3_raw_data *spd, ramctr_timing *ctrl) {
    int dimms = 0, ch_dimms;
    int channel, slot, spd_slot;
    bool can_use_ecc = ctrl->ecc_supported;

    memset(ctrl->rankmap, 0, sizeof(ctrl->rankmap));

    ctrl->extended_temperature_range = 1;
    ctrl->auto_self_refresh = 1;

    FOR_ALL_CHANNELS {
        ctrl->channel_size_mb[channel] = 0;

        ch_dimms = 0;
        for (slot = 0; slot < NUM_SLOTS; slot++) {
            spd_slot = 2 * channel + slot;
            if (spd[spd_slot][SPD_MEMORY_TYPE] == SPD_MEMORY_TYPE_SDRAM_DDR3)
                ch_dimms++;
        }

        for (slot = 0; slot < NUM_SLOTS; slot++) {
            spd_slot = 2 * channel + slot;
            struct dimm_attr_ddr3_st *const dimm = &ctrl->info.dimm[channel][slot];

            spd_xmp_decode_ddr3(dimm, spd[spd_slot], DDR3_XMP_PROFILE_1);
            if (dimm->dram_type != SPD_MEMORY_TYPE_SDRAM_DDR3) {
                spd_decode_ddr3(dimm, spd[spd_slot]);
            } else if (ch_dimms > dimm->dimms_per_channel) {
                spd_decode_ddr3(dimm, spd[spd_slot]);
            } else if (dimm->voltage != 1500) {
                spd_decode_ddr3(dimm, spd[spd_slot]);
            }

            ctrl->spd_crc[channel][slot] =
                spd_ddr3_calc_unique_crc(spd[spd_slot], sizeof(spd_ddr3_raw_data));

            if (dimm->dram_type != SPD_MEMORY_TYPE_SDRAM_DDR3) {
                dimm->ranks = 0;
                dimm->size_mb = 0;
                continue;
            }

            dimms++;
            ctrl->rank_mirror[channel][slot * 2] = 0;
            ctrl->rank_mirror[channel][slot * 2 + 1] = dimm->flags.pins_mirrored;
            ctrl->channel_size_mb[channel] += dimm->size_mb;

            if (!dimm->flags.is_ecc)
                can_use_ecc = false;
            ctrl->auto_self_refresh &= dimm->flags.asr;
            ctrl->extended_temperature_range &= dimm->flags.ext_temp_refresh;

            ctrl->rankmap[channel] |= ((1 << dimm->ranks) - 1) << (2 * slot);
        }

        const u8 rc_0 = ctrl->info.dimm[channel][0].reference_card;
        const u8 rc_1 = ctrl->info.dimm[channel][1].reference_card;
        if (ch_dimms == NUM_SLOTS && rc_0 < 6 && rc_1 < 6) {
            const int ref_card_offset_table[6][6] = {
                { 0, 0, 0, 0, 2, 2 }, { 0, 0, 0, 0, 2, 2 }, { 0, 0, 0, 0, 2, 2 },
                { 0, 0, 0, 0, 1, 1 }, { 2, 2, 2, 1, 0, 0 }, { 2, 2, 2, 1, 0, 0 },
            };
            ctrl->ref_card_offset[channel] = ref_card_offset_table[rc_0][rc_1];
        } else {
            ctrl->ref_card_offset[channel] = 0;
        }
    }

    if (ctrl->ecc_forced || CONFIG(RAMINIT_ENABLE_ECC))
        ctrl->ecc_enabled = can_use_ecc;
    if (ctrl->ecc_forced && !ctrl->ecc_enabled)
        die("ECC mode forced but non-ECC DIMM installed!");
    ctrl->lanes = ctrl->ecc_enabled ? 9 : 8;

    if (!dimms)
        die("No DIMMs were found");
}

int x230_raminit(void) {
    ramctr_timing ctrl;
    spd_ddr3_raw_data spds[4];
    struct smbus sm;
    struct spi sp;
    int have_spi;
    int me_uma_size, err;

    dbg_puts("raminit: start\n");

    /* как coreboot romstage до raminit */
    early_pch_init();               /* LPC decode, BARs (RCBA/PMBASE/GPIOBASE), GbE, GPIO, SMBus */
    systemagent_early_init();       /* BARs northbridge, PAM, VT-d, графика (GGC: 32M UMA+2M GTT), PEG */

    /* лестница breadcrumbs (docs/notes.md): 0x01 — до обучения памяти */
    have_spi = spi_init(&sp) == 0;
    if (have_spi)
        breadcrumb(&sp, 0x01);

    mchbar_setbits32(SAPMCTL, 1 << 0);

    intel_early_me_init();
    me_uma_size = intel_early_me_uma_size();

    wait_txt_clear();
    wrmsr(0x2e6, (msr_t){ .lo = 0, .hi = 0 });

    if ((pci_read_config16(SOUTHBRIDGE, 0xa2) & 0xa0) == 0x20 && mchbar_read32(SSKPD)) {
        mchbar_write32(SSKPD, 0);
        system_reset();             /* как coreboot: для чистого старта нужен сброс */
    }

    early_pch_init_native();
    early_init_dmi();
    early_thermal_init();

    if (smbus_init(&sm)) {
        dbg_puts("raminit: smbus нет\n");
        return -1;
    }

    memset(&ctrl, 0, sizeof(ctrl));
    memset(spds, 0, sizeof(spds));
    reinit_ctrl(&ctrl, cpuid_eax1());

    for (u32 i = 0; i < 4; i++)
        if (x230_cfg.spd_addresses[i])
            read_spd(&sm, &spds[i], x230_cfg.spd_addresses[i]);

    dram_find_spds_ddr3(spds, &ctrl);
    err = try_init_dram_ddr3(&ctrl, 0, false, me_uma_size);

    if (err) {
        /* fallback: выключить канал, на котором упало обучение (как в coreboot) */
        dbg_puts("raminit: training failed, канал ");
        dbg_dec((u32)GET_ERR_CHANNEL(err));
        dbg_puts(" выключаю\n");

        reinit_ctrl(&ctrl, cpuid_eax1());
        memset(spds, 0, sizeof(spds));
        for (u32 i = 0; i < 4; i++)
            if (x230_cfg.spd_addresses[i])
                read_spd(&sm, &spds[i], x230_cfg.spd_addresses[i]);
        dram_find_spds_ddr3(spds, &ctrl);
        disable_channel(&ctrl, GET_ERR_CHANNEL(err));
        err = try_init_dram_ddr3(&ctrl, 0, false, me_uma_size);
    }

    if (err) {
        dbg_puts("raminit: FAILED\n");
        return -1;
    }

    mchbar_write32(CHANNEL_HASH, 0x00a030ce);
    set_scrambling_seed(&ctrl);
    set_normal_operation(&ctrl);
    final_registers(&ctrl);
    dram_zones(&ctrl, 0);

    if (have_spi)
        breadcrumb(&sp, 0x02);      /* 0x02 — обучение прошло */

    dbg_puts("raminit: ok, ram_top 0x");
    dbg_hex(board_ram_top());
    dbg_puts("\n");
    return 0;
}
