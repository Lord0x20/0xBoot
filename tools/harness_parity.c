/* host-проверка: вендоренный coreboot-овский dram_timing() (raminit_native.c)
 * на параметрах из лога X230 даёт те же циклы, что наш raminit_calc и лог.
 * Собирается test_ramcalc.py; сюда же подтянуты cb-файлы целиком (линкуются). */
#include <stdio.h>
#include <string.h>

#include "../board/x230/cb/raminit_native.c"   /* static dram_timing() виден тут */

void die(const char *msg) { fprintf(stderr, "die: %s\n", msg); __builtin_trap(); }
enum platform_type get_platform_type(void) { return PLATFORM_MOBILE; }
void udelay(unsigned int usec) { (void)usec; }
static const struct northbridge_intel_sandybridge_config hcfg = {0};
const struct northbridge_intel_sandybridge_config *config_of_soc(void) { return &hcfg; }

int main(void) {
    ramctr_timing c = {0};
    c.cpu = 0x306a9;              /* Ivy Bridge i5 */
    c.tCK = 320;                  /* DDR3-1600 */
    c.base_freq = 133;
    c.FRQ = 6;
    c.tAA = 3360;
    c.tRCD = 3360;
    c.tRP = 3360;
    c.tRAS = 8960;
    c.tWR = 3840;
    c.tFAW = 7680;
    c.tRRD = 1536;
    c.tRTP = 1920;
    c.tWTR = 1920;
    c.tRFC = 66560;

    dram_timing(&c);

    printf("cwl=%u trcd=%u trp=%u tras=%u twr=%u tfaw=%u trrd=%u trtp=%u twtr=%u trfc=%u\n",
           c.CWL, c.tRCD, c.tRP, c.tRAS, c.tWR, c.tFAW, c.tRRD, c.tRTP, c.tWTR, c.tRFC);
    printf("trefi=%u tmod=%u txsoffset=%u twlo=%u tcke=%u txpdll=%u txp=%u taonpd=%u\n",
           c.tREFI, c.tMOD, c.tXSOffset, c.tWLO, c.tCKE, c.tXPDLL, c.tXP, c.tAONPD);
    return 0;
}
