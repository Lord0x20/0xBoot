/* Trimmed copy of coreboot southbridge/intel/bd82x6x/common.c (GPL-2.0):
 * pch_silicon_revision/type/supported, iobp_poll, pch_iobp_update.
 * changes: no static caches (no globals before RAM), pch_is_mobile dropped. */

#include <console/console.h>
#include <delay.h>
#include <device/pci_def.h>
#include <device/pci_ops.h>
#include <stdint.h>

#include "pch.h"

int pch_silicon_revision(void) {
    return pci_read_config8(PCH_LPC_DEV, PCI_REVISION_ID);
}

int pch_silicon_type(void) {
    return pci_read_config8(PCH_LPC_DEV, PCI_DEVICE_ID + 1);
}

int pch_silicon_supported(int type, int rev) {
    int cur_type = pch_silicon_type();
    int cur_rev = pch_silicon_revision();

    switch (type) {
    case PCH_TYPE_CPT:
        if (cur_type == PCH_TYPE_CPT && cur_rev >= rev)
            return 1;
        if (cur_type == PCH_TYPE_PPT)
            return 1;
        break;
    case PCH_TYPE_PPT:
        if (cur_type == PCH_TYPE_PPT && cur_rev >= rev)
            return 1;
        break;
    }
    return 0;
}

#define IOBP_RETRY 1000
static inline int iobp_poll(void) {
    unsigned int try = IOBP_RETRY;
    u32 data;

    while (try--) {
        data = RCBA32(IOBPS);
        if ((data & 1) == 0)
            return 1;
        udelay(10);
    }
    return 0;
}

void pch_iobp_update(u32 address, u32 andvalue, u32 orvalue) {
    u32 data;

    RCBA32(IOBPIRI) = address;

    if (pch_silicon_supported(PCH_TYPE_CPT, PCH_STEP_B0))
        RCBA32(IOBPS) = IOBPS_RW_BX;
    else
        RCBA32(IOBPS) = IOBPS_READ_AX;
    if (!iobp_poll())
        return;

    data = RCBA32(IOBPD);
    if (!iobp_poll())
        return;

    if ((RCBA32(IOBPS) & 0x6) != 0)
        return;

    data &= andvalue;
    data |= orvalue;

    if (pch_silicon_supported(PCH_TYPE_CPT, PCH_STEP_B0))
        RCBA32(IOBPS) = IOBPS_RW_BX;
    else
        RCBA32(IOBPS) = IOBPS_WRITE_AX;
    if (!iobp_poll())
        return;

    RCBA32(IOBPD) = data;
    if (!iobp_poll())
        return;
}
