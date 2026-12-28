/* Breadcrumb-лог в отдельном 4k секторе верхнего чипа.
 * image offset 0x3E0000 = flash addr 0xBE0000, маппится в 0xFFFE0000.
 * Сектор стоит отдельно от кода (0x3F0000..): даже 64k-erase его не заденет.
 * Запись: 8-байтные записи {0x20-magic, step}, пишем в первый свободный
 * (все FF) слот; кончились — стираем сектор.
 */
#include "log.h"
#include "dbg.h"

#define LOG_FLASH 0xBE0000u
#define LOG_MAP   0xFFFE0000ul
#define LOG_SIZE  4096u
#define REC_MAGIC 0x30327830u       /* "0x20" little-endian */
#define REC_SIZE  8u
#define REC_MAX   (LOG_SIZE / REC_SIZE)

void breadcrumb(struct spi *s, u32 step) {
    dbg_puts("br ");
    dbg_hex(step);
    dbg_puts("\n");

    if (!s)
        return;

    volatile u32 *p = (volatile u32 *)LOG_MAP;
    u32 i;
    for (i = 0; i < REC_MAX; i++) {
        if (p[2 * i] == ~0u && p[2 * i + 1] == ~0u)
            break;
    }
    if (i == REC_MAX) {
        if (spi_erase_4k(s, LOG_FLASH))
            return;
        i = 0;
    }

    u32 rec[2] = { REC_MAGIC, step };
    spi_write(s, LOG_FLASH + i * REC_SIZE, rec, REC_SIZE);
}
