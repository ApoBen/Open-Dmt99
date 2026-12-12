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

clean:
	rm -rf build
.PHONY: test fonts shots clean
