#ifndef MEMTEST_H
#define MEMTEST_H

#include "io.h"

int memtest(u32 start, u32 len);    /* 0 = ok, otherwise the failed step number */

#endif
