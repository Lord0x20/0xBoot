CC      := gcc
LD      := ld
OBJCOPY := objcopy

CFLAGS  := -m64 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -mno-red-zone \
           -fno-asynchronous-unwind-tables -mcmodel=large

OBJS    := build/reset.o build/start.o build/main.o build/spi.o build/log.o build/dbg.o
HDRS    := $(wildcard src/*.h)

all: build/0xboot.rom

build/%.o: src/%.S
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: src/%.c $(HDRS)
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/0xboot.elf: $(OBJS) src/link.ld
	$(LD) -T src/link.ld -nostdlib -o $@ $(OBJS)

build/0xboot.bin: build/0xboot.elf
	$(OBJCOPY) -O binary $< $@

# 64k кода кладём в конец 4M образа: offset 0x3F0000 = 1008 * 4k
build/0xboot.rom: build/0xboot.bin
	truncate -s 4M $@
	dd if=$< of=$@ bs=4k seek=1008 conv=notrunc status=none

run: build/0xboot.rom
	tools/run-qemu.sh

clean:
	rm -rf build

.PHONY: all run clean
