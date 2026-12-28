CC      := gcc
LD      := ld
OBJCOPY := objcopy

CFLAGS  := -m64 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -mno-red-zone \
           -fno-asynchronous-unwind-tables -mcmodel=large

SRCS    := reset start spi log dbg smbus spd dram memtest pch e820 acpi ahci \
           util selftest
OBJS    := $(addprefix build/,$(addsuffix .o,$(SRCS))) build/main.o
TOBJS   := $(addprefix build-test/,$(addsuffix .o,$(SRCS))) build-test/main.o
HDRS    := $(wildcard src/*.h)
DISK    := build/disk.img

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

# --- selftest-сборка: те же исходники + -DSELFTEST (main зовёт selftest) ---

build-test/%.o: src/%.S
	@mkdir -p build-test
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build-test/%.o: src/%.c $(HDRS)
	@mkdir -p build-test
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build-test/0xboot.elf: $(TOBJS) src/link.ld
	$(LD) -T src/link.ld -nostdlib -o $@ $(TOBJS)

build-test/0xboot.bin: build-test/0xboot.elf
	$(OBJCOPY) -O binary $< $@

build-test/0xboot.rom: build-test/0xboot.bin
	truncate -s 4M $@
	dd if=$< of=$@ bs=4k seek=1008 conv=notrunc status=none

run: build/0xboot.rom $(DISK)
	tools/run-qemu.sh

test: build-test/0xboot.rom $(DISK)
	tools/run-qemu.sh build-test/0xboot.rom

# 8M тестовый диск для AHCI: в секторе 0 — метка
$(DISK):
	@mkdir -p build
	truncate -s 8M $@
	printf '0xBoot disk test sector\n' | dd of=$@ bs=1 conv=notrunc status=none

clean:
	rm -rf build build-test

.PHONY: all run test clean
