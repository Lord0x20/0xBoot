#ifndef DRAM_H
#define DRAM_H

#include "smbus.h"
#include "spd.h"

struct dram_plan {
    u32 mts;            /* скорость: 800/1066/1333/1600 */
    u8  cl;             /* CAS latency */
};

void dram_plan_get(const struct dimm *d, struct dram_plan *p);
int dram_scan(struct smbus *s);

#endif
