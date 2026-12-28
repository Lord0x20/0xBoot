#ifndef FAT_H
#define FAT_H

#include "io.h"
#include "ahci.h"

/* read-only FAT32: MBR -> раздел 0x0B/0x0C -> BPB -> 8.3 имена в корне */
struct fat {
    struct ahci *a;
    u32 part_lba;
    u32 bps;
    u32 spc;            /* секторов в кластере */
    u32 fat_lba;
    u32 fat_sz;         /* секторов в FAT */
    u32 data_lba;
    u32 root;           /* стартовый кластер корня */
    u32 cache_lba;
    u8  cache[512];
};

int fat_init(struct fat *f, struct ahci *a);
int fat_find(struct fat *f, const char *name, u32 *cluster, u32 *size);
int fat_read(struct fat *f, u32 cluster, u32 off, void *buf, u32 len);

#endif
