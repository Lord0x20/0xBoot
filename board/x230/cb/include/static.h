#ifndef CB_STATIC_H
#define CB_STATIC_H

#include <northbridge/intel/sandybridge/chip.h>

/* у нас нет devicetree: возвращает статический конфиг из board/x230/raminit.c */
const struct northbridge_intel_sandybridge_config *config_of_soc(void);

#endif
