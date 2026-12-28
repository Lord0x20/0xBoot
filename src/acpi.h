#ifndef ACPI_H
#define ACPI_H

#include "io.h"

#define ACPI_RSDP 0x3F0000ul

void acpi_build(void);
int acpi_verify(void);          /* число таблиц в XSDT или <0 */

#endif
