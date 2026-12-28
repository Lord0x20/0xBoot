#ifndef LOG_H
#define LOG_H

#include "io.h"
#include "spi.h"

void breadcrumb(struct spi *s, u32 step);

#endif
