# Makefile for the Embedded C exercise programs
#
#   make          build everything
#   make run      build and run everything
#   make strict   rebuild with -Wconversion etc. (expect extra warnings - that's the lesson)
#   make ub       build the UB/fault demos with sanitizers enabled
#   make clean

CC      ?= gcc
CSTD    := -std=c99
WARN    := -Wall -Wextra
CFLAGS  := $(CSTD) $(WARN) -O2

# Stricter set - what a real embedded project should compile clean against
STRICT  := $(CSTD) -Wall -Wextra -Wpedantic -Wconversion -Wsign-compare \
           -Wshadow -Wstrict-prototypes -Wcast-align -Wundef -O2

SRCS := 01_sizes_and_layout.c \
        02_endianness.c \
        03_pointers.c \
        04_struct_packing.c \
        05_bit_ops.c \
        06_ub_demos.c \
        07_register_sim.c \
        08_ring_buffer.c \
        09_misra_fixme.c \
        10_hardfault_patterns.c

BINS := $(SRCS:.c=)

.PHONY: all run strict ub clean

all: $(BINS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $<

run: all
	@for b in $(BINS); do \
		echo ""; \
		echo "################################################################"; \
		echo "## $$b"; \
		echo "################################################################"; \
		./$$b || echo "(exited non-zero)"; \
	done

# Rebuild with the strict warning set. Some warnings are EXPECTED here -
# read them, they are the same conversions MISRA rule 10.x is about.
strict:
	@for s in $(SRCS); do \
		echo "--- $$s ---"; \
		$(CC) $(STRICT) -fsyntax-only $$s || true; \
	done

# Sanitizer builds of the two files that can deliberately misbehave
ub:
	$(CC) $(CSTD) $(WARN) -DTRIGGER_UB -fsanitize=undefined -g \
		-o 06_ub_demos_bad 06_ub_demos.c
	$(CC) $(CSTD) $(WARN) -DTRIGGER_FAULTS -fsanitize=undefined,address -g \
		-o 10_hardfault_patterns_bad 10_hardfault_patterns.c
	@echo ""
	@echo "Built 06_ub_demos_bad and 10_hardfault_patterns_bad."
	@echo "Run them to watch the sanitizers report each defect."

clean:
	rm -f $(BINS) 06_ub_demos_bad 10_hardfault_patterns_bad
