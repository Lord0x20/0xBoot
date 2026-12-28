#ifndef ACPI_H
#define ACPI_H

#include "io.h"

void acpi_build(void);
int acpi_verify(void);          /* число таблиц в XSDT или <0 */

#endif
