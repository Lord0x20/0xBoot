#ifndef CB_DELAY_H
#define CB_DELAY_H

void udelay(unsigned int usec);

static inline void mdelay(unsigned int msec) {
    while (msec--)
        udelay(1000);
}

#endif
