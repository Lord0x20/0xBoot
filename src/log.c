/* Breadcrumb-лог в отдельном 4k секторе флеша (адреса — из board).
 * Запись: 8-байтные записи {0x20-magic, step}, пишем в первый свободный
 * (все FF) слот; кончились — стираем сектор.
 */
#include "log.h"
#include "dbg.h"
#include "board.h"

#define LOG_SIZE  4096u
#define REC_MAGIC 0x30327830u       /* "0x20" little-endian */
#define REC_SIZE  8u
#define REC_MAX   (LOG_SIZE / REC_SIZE)

void breadcrumb(struct spi *s, u32 step) {
    dbg_puts("br ");
    dbg_hex(step);
    dbg_puts("\n");

    if (!s || !board.log_flash)
        return;

    volatile u32 *p = (volatile u32 *)(unsigned long)board.log_map;
    u32 i;
    for (i = 0; i < REC_MAX; i++) {
        if (p[2 * i] == ~0u && p[2 * i + 1] == ~0u)
            break;
    }
    if (i == REC_MAX) {
        if (spi_erase_4k(s, board.log_flash))
            return;
        i = 0;
    }

    u32 rec[2] = { REC_MAGIC, step };
    /* XXX: на живом PCH запись/erase не проверены — только сборка и readlog.py */
    spi_write(s, board.log_flash + i * REC_SIZE, rec, REC_SIZE);
    /* маппинг флеша — MTRR WP (чтения кэшируются), SPI-запись идёт мимо кэша:
     * без сброса линии следующий breadcrumb увидит в кэше старые FF и затрёт слот */
    __asm__ volatile ("clflush (%0)" : : "r"((const void *)(p + 2 * i)) : "memory");
}
