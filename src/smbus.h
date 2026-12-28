#ifndef SMBUS_H
#define SMBUS_H

#include "io.h"

struct smbus {
    u16 io;
};

int smbus_init(struct smbus *s);
int smbus_read_byte(struct smbus *s, u8 dev, u8 cmd);
int smbus_write_byte(struct smbus *s, u8 dev, u8 cmd, u8 val);

#endif
