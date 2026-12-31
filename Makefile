CC      := gcc
LD      := ld
OBJCOPY := objcopy

CFLAGS  := -m64 -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-pie \
           -fno-stack-protector -fno-builtin -mno-red-zone \
           -fno-asynchronous-unwind-tables -mcmodel=large -Isrc -Ibuild

BOARD   ?= q35
ifeq ($(BOARD),q35)
OUT     := build
else
OUT     := build-$(BOARD)
endif

SRCS    := reset start spi log dbg smbus spd dram memtest raminit_calc pch e820 \
           acpi ahci fat linux linux_enter reboot util selftest
ifeq ($(BOARD),x230)
CFLAGS  += -DBOARD_CAR
CB_SRCS := raminit_common raminit_native raminit_iosav raminit_shared raminit_tables \
           ddr3 ddr_common early_pch early_thermal early_dmi early_init \
           pch_common_trim gpio gpio_x230
CB_OBJS := $(addprefix $(OUT)/cb_,$(addsuffix .o,$(CB_SRCS))) $(OUT)/raminit.o $(OUT)/x230_car.o
endif
OBJS    := $(addprefix $(OUT)/,$(addsuffix .o,$(SRCS))) $(OUT)/board.o $(OUT)/main.o $(CB_OBJS)
TOBJS   := $(addprefix build-test/,$(addsuffix .o,$(SRCS))) build-test/board.o build-test/main.o
HDRS    := $(wildcard src/*.h)
BOARDSRC := board/$(BOARD)/board.c
CBFLAGS := -Iboard/x230/cb -Iboard/x230/cb/include $(CFLAGS) \
           -Wno-unused-parameter -Wno-sign-compare -Wno-unused-but-set-variable \
           -Wno-unused-variable -Wno-unused-const-variable -Wno-ignored-qualifiers
CB_HDRS := $(shell find board/x230/cb -name '*.h' 2>/dev/null)
# -Werror for our code only (src/, board/): vendor builds with CBFLAGS
CFLAGS  += -Werror
KERNEL  ?= /boot/vmlinuz-linux
DISK    := build/disk.img

all: $(OUT)/0xboot.rom

$(OUT)/%.o: src/%.S
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/%.o: src/%.c $(HDRS)
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/board.o: $(BOARDSRC) $(HDRS)
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

# vendored coreboot raminit (BOARD=x230 only): shims come BEFORE -Isrc so that
# <spd.h>/<string.h> etc. resolve from cb/include
$(OUT)/cb_%.o: board/x230/cb/%.c $(CB_HDRS)
	@mkdir -p $(OUT)
	$(CC) $(CBFLAGS) -c $< -o $@

$(OUT)/raminit.o: board/x230/raminit.c $(HDRS) board/x230/cb/raminit_common.h
	@mkdir -p $(OUT)
	$(CC) $(CBFLAGS) -c $< -o $@

$(OUT)/x230_car.o: board/x230/x230_car.S
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

# SPD vectors from test/spd/*.hex -> build/spd_vec.h (for selftest)
build/spd_vec.h: test/spd/*.hex tools/spd2c.py
	@mkdir -p build
	python3 tools/spd2c.py test/spd/*.hex > $@

$(OUT)/selftest.o build-test/selftest.o: build/spd_vec.h

# DSDT AML (tools/mkdsdt.py) -> build/dsdt_aml.h: array + _CRS offsets
build/dsdt_aml.h: tools/mkdsdt.py
	@mkdir -p build
	python3 tools/mkdsdt.py > $@

$(OUT)/acpi.o build-test/acpi.o: build/dsdt_aml.h

$(OUT)/0xboot.elf: $(OBJS) src/link.ld
	$(LD) -T src/link.ld -nostdlib -o $@ $(OBJS)

$(OUT)/0xboot.bin: $(OUT)/0xboot.elf
	$(OBJCOPY) -O binary $< $@

# ELF is linked at 0xFFC80000: offset 0x80000 in the 4M image (4k block 128)
$(OUT)/0xboot.rom: $(OUT)/0xboot.bin
	truncate -s 4M $@
	dd if=$< of=$@ bs=4k seek=128 conv=notrunc status=none

# --- selftest build: q35 + -DSELFTEST (main calls selftest) ---

build-test/%.o: src/%.S
	@mkdir -p build-test
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build-test/%.o: src/%.c $(HDRS)
	@mkdir -p build-test
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build-test/board.o: board/q35/board.c $(HDRS)
	@mkdir -p build-test
	$(CC) $(CFLAGS) -DSELFTEST -c $< -o $@

build-test/0xboot.elf: $(TOBJS) src/link.ld
	$(LD) -T src/link.ld -nostdlib -o $@ $(TOBJS)

build-test/0xboot.bin: build-test/0xboot.elf
	$(OBJCOPY) -O binary $< $@

build-test/0xboot.rom: build-test/0xboot.bin
	truncate -s 4M $@
	dd if=$< of=$@ bs=4k seek=128 conv=notrunc status=none

run: build/0xboot.rom $(DISK)
	tools/run-qemu.sh

# selftest ends with reboot (0xCF9): qemu with -no-reboot exits with rc 0
test: build-test/0xboot.rom $(DISK)
	ALLOW_RESET=1 tools/run-qemu.sh build-test/0xboot.rom | tee build/test.log
	@grep -q "selftest PASS" build/test.log || { echo "selftest: no PASS" >&2; exit 1; }

# everything: q35 selftest + host tests + BOARD=x230 build
check: test
	python3 -m unittest discover -s tools -p 'test_*.py'
	$(MAKE) BOARD=x230
	@test "$$(stat -c%s build-x230/0xboot.rom)" = "4194304" && echo "x230 rom: 4M ok"

# initramfs: static /init without libc, just ioperm + outb to qemu ports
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

# AHCI disk: MBR + FAT32 with BZIMAGE and INITRD
$(DISK): $(KERNEL) build/initrd.img tools/mkdisk.sh
	tools/mkdisk.sh $(KERNEL) build/initrd.img $@

clean:
	rm -rf build build-test build-*

.PHONY: all run test check clean
