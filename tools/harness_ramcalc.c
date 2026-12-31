/* host harness for test_ramcalc.py: runs src/raminit_calc.c and prints the fields.
 * usage: harness <ivy> <tck> <cas_supported> <taa> <trcd> <trp> <tras> <twr> <tfaw>
 *                 <trrd> <trtp> <twtr> <trfc>
 */
#include <stdio.h>
#include <stdlib.h>
#include "raminit_calc.h"

int main(int argc, char **argv) {
    if (argc != 14) {
        fprintf(stderr, "args\n");
        return 2;
    }
    struct ram_calc c = {0};
    c.ivy = (u8)atoi(argv[1]);
    c.tck = (u32)atoi(argv[2]);
    c.cas_supported = (u16)strtoul(argv[3], NULL, 0);
    c.taa_in = (u32)atoi(argv[4]);
    c.trcd_in = (u32)atoi(argv[5]);
    c.trp_in = (u32)atoi(argv[6]);
    c.tras_in = (u32)atoi(argv[7]);
    c.twr_in = (u32)atoi(argv[8]);
    c.tfaw_in = (u32)atoi(argv[9]);
    c.trrd_in = (u32)atoi(argv[10]);
    c.trtp_in = (u32)atoi(argv[11]);
    c.twtr_in = (u32)atoi(argv[12]);
    c.trfc_in = (u32)atoi(argv[13]);

    if (ram_calc_timings(&c) != 0) {
        printf("ret=-1\n");
        return 1;
    }
    printf("ret=0 base=%u frq=%u cas=%u cwl=%u\n", c.base_freq, c.frq, c.cas, c.cwl);
    printf("trcd=%u trp=%u tras=%u twr=%u tfaw=%u trrd=%u trtp=%u twtr=%u trfc=%u\n",
           c.trcd, c.trp, c.tras, c.twr, c.tfaw, c.trrd, c.trtp, c.twtr, c.trfc);
    printf("trefi=%u tmod=%u txsoffset=%u twlo=%u tcke=%u txpdll=%u txp=%u taonpd=%u\n",
           c.trefi, c.tmod, c.txsoffset, c.twlo, c.tcke, c.txpdll, c.txp, c.taonpd);
    printf("dbp=0x%08x rap=0x%08x othp=0x%08x dtp=0x%08x rftp=0x%08x srftp=0x%08x\n",
           c.reg_dbp, c.reg_rap, c.reg_othp, c.reg_dtp, c.reg_rftp, c.reg_srftp);
    return 0;
}
