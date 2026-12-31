/* Breadcrumb log in a spare 4k flash sector (addresses come from board).
 * Records are 8 bytes: {0x20 magic, step}, written into the first free (all FF)
 * slot; no slot left -> erase the sector.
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
    /* XXX: write/erase never ran on a real PCH */
    spi_write(s, board.log_flash + i * REC_SIZE, rec, REC_SIZE);
    /* mapped flash is MTRR WP (reads are cached), the SPI write goes around the cache:
     * without dropping the line the next breadcrumb sees stale FF and overwrites the slot */
    __asm__ volatile ("clflush (%0)" : : "r"((const void *)(p + 2 * i)) : "memory");
}
