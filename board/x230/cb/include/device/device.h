#ifndef CB_DEVICE_H
#define CB_DEVICE_H

#include <types.h>
#include <commonlib/helpers.h>

struct device {
    u8 enabled;
    void *chip_info;
};

const struct device *pcidev_on_root(u8 dev, u8 fn);

#endif
