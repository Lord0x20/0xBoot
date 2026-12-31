/* coreboot type shim for the vendored raminit (BOARD=x230 builds only). */
#ifndef CB_TYPES_H
#define CB_TYPES_H

#include <stdint.h>     /* our shim: uintN_t + u8..s64 */
#include <stddef.h>
#include <stdbool.h>

#define __packed        __attribute__((packed))
#define __aligned(x)    __attribute__((aligned(x)))
#ifndef __always_inline
#define __always_inline inline __attribute__((always_inline))
#endif
#ifndef __weak
#define __weak __attribute__((weak))
#endif
#ifndef __noreturn
#define __noreturn __attribute__((noreturn))
#endif
#ifndef static_assert
#define static_assert   _Static_assert
#endif

/* no Kconfig here: everything off, TSEG as in the log (8M) */
#define CONFIG(x) 0
#define CONFIG_SMM_TSEG_SIZE (8u << 20)
#define CONFIG_IGD_DEFAULT_UMA_INDEX 0     /* 32M UMA (as in the coreboot x230 log) */
#define CONFIG_FIXED_RCBA_MMIO_BASE   ((uintptr_t)0xfed1c000u)
#define CONFIG_FIXED_MCHBAR_MMIO_BASE ((uintptr_t)0xfed10000u)
#define CONFIG_FIXED_DMIBAR_MMIO_BASE ((uintptr_t)0xfed18000u)
#define CONFIG_FIXED_EPBAR_MMIO_BASE  ((uintptr_t)0xfed19000u)

/* coreboot stage env: we have one stage, but early code checks these */
#define ENV_RAMINIT       1
#define ENV_INITIAL_STAGE 1
#define ENV_BOOTBLOCK     0

#ifndef BIT
#define BIT(x) (1U << (x))
#endif

struct device;                  /* pch.h: void pch_enable(struct device *dev) */

void die(const char *msg) __noreturn;

#endif
