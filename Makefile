CC      := gcc
LD      := ld
OBJCOPY := objcopy

CFLAGS  := -m64 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -mno-red-zone \
           -fno-asynchronous-unwind-tables -mcmodel=large

SRCS    := reset start spi log dbg smbus spd dram memtest pch e820 acpi ahci \
           fat linux linux_enter reboot util selftest
OBJS    := $(addprefix build/,$(addsuffix .o,$(SRCS))) build/main.o
TOBJS   := $(addprefix build-test/,$(addsuffix .o,$(SRCS))) build-test/main.o
HDRS    := $(wildcard src/*.h)
KERNEL  ?= /boot/vmlinuz-linux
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

# selftest в конце дергает reboot (0xCF9): qemu с -no-reboot выходит с rc 0
test: build-test/0xboot.rom $(DISK)
	ALLOW_RESET=1 tools/run-qemu.sh build-test/0xboot.rom | tee build/test.log
	@grep -q "selftest PASS" build/test.log || { echo "selftest: нет PASS" >&2; exit 1; }

# initramfs: статический /init без libc, только ioperm + outb в qemu-порты
build/init: test/init.c
	@mkdir -p build
	$(CC) -Os -static -nostdlib -no-pie -ffreestanding -fno-stack-protector \
	    -fno-asynchronous-unwind-tables -Wl,-e,_start -o $@ $<

build/initrd.img: build/init
	rm -rf build/initrd
	mkdir -p build/initrd/dev
	cp build/init build/initrd/init
	chmod 755 build/initrd/init
	(cd build/initrd && printf 'dev\ninit\n' | cpio -o -H newc 2>/dev/null | gzip -9) > $@

# диск для AHCI: MBR + FAT32, на нём BZIMAGE и INITRD
$(DISK): $(KERNEL) build/initrd.img tools/mkdisk.sh
	tools/mkdisk.sh $(KERNEL) build/initrd.img $@

clean:
	rm -rf build build-test

.PHONY: all run test clean
