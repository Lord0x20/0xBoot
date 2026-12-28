#ifndef LINUX_H
#define LINUX_H

#include "io.h"
#include "ahci.h"
#include "e820.h"

/* 0 = прыгнули в ядро (не возвращается), <0 = не получилось */
int linux_boot(struct ahci *a, const struct e820_entry *map, u32 n, u32 ram_top);

#endif
