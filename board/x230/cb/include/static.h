#ifndef CB_STATIC_H
#define CB_STATIC_H

#include <northbridge/intel/sandybridge/chip.h>

/* no devicetree: returns the static config from board/x230/raminit.c */
const struct northbridge_intel_sandybridge_config *config_of_soc(void);

#endif
