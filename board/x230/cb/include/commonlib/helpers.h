#ifndef CB_HELPERS_H
#define CB_HELPERS_H

#include <types.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#ifndef BIT
#define BIT(x) (1u << (x))
#endif

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define DIV_ROUND_CLOSEST(n, d) (((n) / (d)) + ((((n) % (d)) * 2) >= (d) ? 1 : 0))

#define ALIGN_UP(x, a)   (((x) + (a) - 1) & ~((typeof(x))(a) - 1))
#define ALIGN_DOWN(x, a) ((x) & ~((typeof(x))(a) - 1))
#define ALIGN(x, a)      ALIGN_UP(x, a)

static inline int is_power_of_2(u64 x) {
    return x && !(x & (x - 1));
}

#endif
