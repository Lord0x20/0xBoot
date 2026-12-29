#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include "io.h"

void *memset(void *p, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int streq(const char *a, const char *b);
void halt(void) __attribute__((noreturn));

#endif
