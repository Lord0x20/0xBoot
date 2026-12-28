#include "reboot.h"
#include "io.h"

/* ICH9 RST_CNT: bit1 SYS_RST | bit2 RC -> полный сброс.
 * то же значение лежит в FADT.reset_value (0x06) */
void reboot(void) {
    outb(0xCF9, 0x06);
    for (;;)
        __asm__ volatile ("cli; hlt");
}
