# SPDX-License-Identifier: GPL-3.0-or-later
CC ?= gcc
FW_VER ?= 0.10.0
FW_GIT := $(shell git rev-parse --short HEAD 2>/dev/null || echo dev)
VERFLAGS = -DFW_VER=\"$(FW_VER)\" -DFW_GIT=\"$(FW_GIT)\"
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all $(VERFLAGS)
UI = $(wildcard ui/*.c)
TESTS = $(patsubst tests/%.c,build/%,$(wildcard tests/test_*.c))

test: $(TESTS)
	@set -e; for t in $^; do ./$$t; done

build/%: tests/%.c $(UI) $(wildcard ui/*.h meter/*.[ch] power/*.[ch] hw/*.[ch] game/*.[ch])
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< $(UI)

fonts:
	python3 tools/fonts.py
	python3 tools/mkfont.py
	python3 tools/logo.py

shots:
	@mkdir -p build/shots
	$(CC) $(CFLAGS) -o build/host host/main.c $(UI)
	./build/host
	python3 tools/shots.py

# Cihaz yazılımı. CROSS: rv32imac destekleyen herhangi bir riscv gcc öneki
CROSS ?= riscv32-esp-elf-
HWFLAGS = -std=c11 -Os -g -Wall -Wextra -Werror -march=rv32imac -mabi=ilp32 -msmall-data-limit=0 -ffreestanding -ffunction-sections -fdata-sections $(VERFLAGS)
diag:
	@mkdir -p build
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/diag.elf hw/start.S hw/main_diag.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c hw/diag.c ui/gfx.c ui/theme.c ui/font_data.c -lc -lgcc
	$(CROSS)objcopy -O binary build/diag.elf build/diag.bin
	$(CROSS)size build/diag.elf

app:
	@mkdir -p build
	@mkdir -p build/uiobj
	@for f in $(UI); do $(CROSS)gcc $(HWFLAGS) -msave-restore -c $$f -o build/uiobj/$$(basename $$f).o || exit 1; done
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/app.elf hw/start.S hw/main.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c hw/adc.c hw/store.c hw/w25q.c hw/gallery.c hw/usb_disk.c hw/link.c game/voltdoom.c game/nes.c meter/packet.c meter/cont.c meter/smart.c power/power.c third_party/potat99/dmt99_asic.c build/uiobj/*.o -lc -lgcc
	$(CROSS)objcopy -O binary build/app.elf build/app.bin
	$(CROSS)size build/app.elf

doom:
	@mkdir -p build
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/doom.elf hw/start.S game/main_doom.c game/doom.c ui/gfx.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c -lc -lgcc
	$(CROSS)objcopy -O binary build/doom.elf build/doom.bin
	$(CROSS)size build/doom.elf

nes:
	@mkdir -p build
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/nes.elf hw/start.S game/main_nes.c game/nes.c ui/gfx.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c -lc -lgcc
	$(CROSS)objcopy -O binary build/nes.elf build/nes.bin
	$(CROSS)size build/nes.elf

boot:
	mkdir -p build
	$(CROSS)gcc -march=rv32imac -mabi=ilp32 -Os -Wall -Wextra -Werror -ffreestanding -nostdlib \
		-T boot/link.ld boot/start.S boot/main.c boot/usbfs_msc.c hw/lcd.c hw/pwm.c hw/keys.c -lgcc -o build/boot.elf
	$(CROSS)objcopy -O binary build/boot.elf build/boot.bin
	$(CROSS)size build/boot.elf

clean:
	rm -rf build
.PHONY: test fonts shots diag app doom nes boot clean
