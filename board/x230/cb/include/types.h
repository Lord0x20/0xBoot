/* Шим coreboot-типов для вендоренного raminit (только сборка BOARD=x230). */
#ifndef CB_TYPES_H
#define CB_TYPES_H

#include <stdint.h>     /* наш шим: uintN_t + u8..s64 */
#include <stddef.h>
#include <stdbool.h>

#define __packed        __attribute__((packed))
#define __aligned(x)    __attribute__((aligned(x)))
#ifndef __always_inline
#define __always_inline inline __attribute__((always_inline))
#endif
#ifndef static_assert
#define static_assert   _Static_assert
#endif

/* у нас нет Kconfig: всё выключено, TSEG как в логе (8M) */
#define CONFIG(x) 0
#define CONFIG_SMM_TSEG_SIZE (8u << 20)

void die(const char *msg);

#endif
