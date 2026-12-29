/* Шим <stdint.h> для cb-кода: заодно тянет coreboot-типы u8..u64.
 * Типы подобраны так, чтобы совпадать с нашим src/io.h (uintN_t). */
#ifndef CB_STDINT_H
#define CB_STDINT_H

typedef signed char        int8_t;
typedef unsigned char      uint8_t;
typedef short              int16_t;
typedef unsigned short     uint16_t;
typedef int                int32_t;
typedef unsigned int       uint32_t;
typedef long               int64_t;
typedef unsigned long      uint64_t;
typedef long               intptr_t;
typedef unsigned long      uintptr_t;

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t   s8;
typedef int16_t  s16;
typedef int32_t  s32;
typedef int64_t  s64;

#define UINT8_MAX  0xffU
#define UINT16_MAX 0xffffU
#define UINT24_MAX 0xffffffU
#define UINT32_MAX 0xffffffffU
#define UINT64_MAX 0xffffffffffffffffULL
#define INT16_MAX  32767
#define INT32_MAX  2147483647

#endif
