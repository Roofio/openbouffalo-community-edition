# Build all examples: make
# Cross-compile: make CC=riscv64-unknown-linux-gnu-gcc
# Single program: cc blink.c -o blink $(shell pkg-config --cflags --libs ox64-pin)
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra

OX64_FLAGS := $(shell pkg-config --cflags --libs ox64-pin 2>/dev/null || echo -lox64pin -pthread)

PROGRAMS := $(basename $(wildcard *.c))

all: $(PROGRAMS)

%: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@ $(LDFLAGS) $(OX64_FLAGS)

clean:
	rm -f $(PROGRAMS)

.PHONY: all clean
