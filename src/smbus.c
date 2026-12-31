/* ICH9/PCH SMBus, byte-data only (SPD is read and written byte by byte).
 * PCI 0:31.3: BAR 0x20 (I/O, 32 bytes), HOSTC 0x40 (HST_EN=1, SMI/I2C=0).
 * registers as in coreboot common/smbus.c (I801).
 */
#include "smbus.h"
#include "pci.h"

#define SMB_DEV   31
#define SMB_FN    3
#define CFG_BAR   0x20
#define CFG_HOSTC 0x40
#define CFG_CG    0x80          /* clock gating, same as coreboot pch_smbus_init */

#define R_STS  0x00
#define R_CNT  0x02
#define R_CMD  0x03
#define R_XMIT 0x04
#define R_D0   0x05
#define R_D1   0x06

#define STS_BUSY 0x01
#define STS_INTR 0x02
#define STS_ERR  0x1C           /* DEV_ERR | BUS_ERR | FAILED */
#define STS_SKIP 0xE0           /* BYTE_DONE | INUSE | SMBALERT: not status bits */

#define CNT_BYTE_DATA 0x08      /* 2 << 2 */
#define CNT_START     0x40

static u8 rd(struct smbus *s, u8 off) { return inb(s->io + off); }
static void wr(struct smbus *s, u8 off, u8 v) { outb(s->io + off, v); }

int smbus_init(struct smbus *s) {
    if ((pci_read32(SMB_DEV, SMB_FN, 0) & 0xFFFF) == 0xFFFF)
        return -1;

    u32 bar = pci_read32(SMB_DEV, SMB_FN, CFG_BAR);
    u16 io = (u16)(bar & ~0x1Fu);

    if (!io) {
        io = 0x400;             /* PMBASE is not set up yet, 0x400 is free */
        pci_write32(SMB_DEV, SMB_FN, CFG_BAR, (u32)io | 1);
    }
    s->io = io;

    /* without COMMAND.IOSE the I/O BAR stays undecoded (qemu and real HW) */
    pci_write16(SMB_DEV, SMB_FN, 0x04,
                (u16)(pci_read16(SMB_DEV, SMB_FN, 0x04) | 0x01));

    /* turn off SMBus clock gating (bits 8,10,12,14) */
    pci_write16(SMB_DEV, SMB_FN, CFG_CG,
                (u16)(pci_read16(SMB_DEV, SMB_FN, CFG_CG) & ~0x5500));

    /* HST_EN=1, SMB_SMI_EN=0, I2C_EN=0 */
    u8 hostc = pci_read8(SMB_DEV, SMB_FN, CFG_HOSTC);
    pci_write8(SMB_DEV, SMB_FN, CFG_HOSTC, (u8)((hostc & ~0x06) | 0x01));

    wr(s, R_STS, 0xFF);
    wr(s, R_CNT, 0);
    return 0;
}

static int wait_idle(struct smbus *s) {
    u32 t = 1000000;
    while ((rd(s, R_STS) & STS_BUSY) && --t)
        inb(0x80);              /* io delay so this is not a tight spin */
    return t ? 0 : -1;
}

static int wait_done(struct smbus *s) {
    u32 t = 1000000;
    u8 st;
    do {
        inb(0x80);
        st = rd(s, R_STS);
        if (!(st & STS_BUSY) && (st & ~STS_SKIP))
            break;
    } while (--t);

    if (!t)
        return -1;
    return (st & STS_INTR) && !(st & STS_ERR) ? 0 : -1;
}

static int start_tx(struct smbus *s, u8 xmit) {
    if (wait_idle(s))
        return -1;
    wr(s, R_STS, 0xFF);         /* w1c: clear stale INTR/errors */
    wr(s, R_CNT, CNT_BYTE_DATA);
    wr(s, R_XMIT, xmit);
    return 0;
}

int smbus_read_byte(struct smbus *s, u8 dev, u8 cmd) {
    if (start_tx(s, (u8)((dev << 1) | 1)))
        return -1;
    wr(s, R_CMD, cmd);
    wr(s, R_D0, 0);
    wr(s, R_D1, 0);
    wr(s, R_CNT, CNT_BYTE_DATA | CNT_START);
    if (wait_done(s))
        return -1;
    return rd(s, R_D0);
}

int smbus_write_byte(struct smbus *s, u8 dev, u8 cmd, u8 val) {
    if (start_tx(s, (u8)(dev << 1)))
        return -1;
    wr(s, R_CMD, cmd);
    wr(s, R_D0, val);
    wr(s, R_CNT, CNT_BYTE_DATA | CNT_START);
    return wait_done(s);
}
