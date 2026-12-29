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
# -Werror только для своего кода (src/, board/): вендор компилируется с CBFLAGS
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

# вендоренный raminit coreboot (только BOARD=x230): шимы идут ПЕРЕД -Isrc,
# чтобы <spd.h>/<string.h> и т.п. брались из cb/include
$(OUT)/cb_%.o: board/x230/cb/%.c $(CB_HDRS)
	@mkdir -p $(OUT)
	$(CC) $(CBFLAGS) -c $< -o $@

$(OUT)/raminit.o: board/x230/raminit.c $(HDRS) board/x230/cb/raminit_common.h
	@mkdir -p $(OUT)
	$(CC) $(CBFLAGS) -c $< -o $@

$(OUT)/x230_car.o: board/x230/x230_car.S
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

# векторы SPD из test/spd/*.hex -> build/spd_vec.h (для selftest)
build/spd_vec.h: test/spd/*.hex tools/spd2c.py
	@mkdir -p build
	python3 tools/spd2c.py test/spd/*.hex > $@

$(OUT)/selftest.o build-test/selftest.o: build/spd_vec.h

# AML для DSDT (tools/mkdsdt.py) -> build/dsdt_aml.h: массив + смещения _CRS
build/dsdt_aml.h: tools/mkdsdt.py
	@mkdir -p build
	python3 tools/mkdsdt.py > $@

$(OUT)/acpi.o build-test/acpi.o: build/dsdt_aml.h

$(OUT)/0xboot.elf: $(OBJS) src/link.ld
	$(LD) -T src/link.ld -nostdlib -o $@ $(OBJS)

$(OUT)/0xboot.bin: $(OUT)/0xboot.elf
	$(OBJCOPY) -O binary $< $@

# ELF грузится с 0xFFC80000: в 4M образе это offset 0x80000 (4k-блок 128)
$(OUT)/0xboot.rom: $(OUT)/0xboot.bin
	truncate -s 4M $@
	dd if=$< of=$@ bs=4k seek=128 conv=notrunc status=none

# --- selftest-сборка: q35 + -DSELFTEST (main зовёт selftest) ---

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

# selftest в конце дергает reboot (0xCF9): qemu с -no-reboot выходит с rc 0
test: build-test/0xboot.rom $(DISK)
	ALLOW_RESET=1 tools/run-qemu.sh build-test/0xboot.rom | tee build/test.log
	@grep -q "selftest PASS" build/test.log || { echo "selftest: нет PASS" >&2; exit 1; }

# всё сразу: q35 selftest + host-тесты + сборка под x230
check: test
	python3 -m unittest discover -s tools -p 'test_*.py'
	$(MAKE) BOARD=x230
	@test "$$(stat -c%s build-x230/0xboot.rom)" = "4194304" && echo "x230 rom: 4M ok"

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
	rm -rf build build-test build-*

.PHONY: all run test check clean
