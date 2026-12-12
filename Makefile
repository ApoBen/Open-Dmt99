# SPDX-License-Identifier: GPL-3.0-or-later
CC ?= gcc
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all
UI = $(wildcard ui/*.c)
TESTS = $(patsubst tests/%.c,build/%,$(wildcard tests/test_*.c))

test: $(TESTS)
	@set -e; for t in $^; do ./$$t; done

build/%: tests/%.c $(UI) $(wildcard ui/*.h)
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
HWFLAGS = -std=c11 -Os -g -Wall -Wextra -Werror -march=rv32imac -mabi=ilp32 -msmall-data-limit=0 -ffreestanding -ffunction-sections -fdata-sections
diag:
	@mkdir -p build
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/diag.elf hw/start.S hw/main_diag.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c hw/diag.c ui/gfx.c ui/theme.c ui/font_data.c -lc -lgcc
	$(CROSS)objcopy -O binary build/diag.elf build/diag.bin
	$(CROSS)size build/diag.elf

app:
	@mkdir -p build
	$(CROSS)gcc $(HWFLAGS) -nostartfiles -T hw/link.ld -Wl,--gc-sections -o build/app.elf hw/start.S hw/main.c hw/sys.c hw/lcd.c hw/pwm.c hw/uart.c hw/keys.c hw/adc.c meter/packet.c meter/cont.c power/power.c third_party/potat99/dmt99_asic.c $(UI) -lc -lgcc
	$(CROSS)objcopy -O binary build/app.elf build/app.bin
	$(CROSS)size build/app.elf

clean:
	rm -rf build
.PHONY: test fonts shots diag app clean
