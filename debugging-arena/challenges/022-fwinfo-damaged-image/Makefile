# Debugging Arena 022 - fwinfo, the firmware package inspector
#
#   make            build fwinfo, the sample packages and the tests
#   make run        run fwinfo on a good, a truncated and a bit-flipped package
#   make test       run the test suite (exit status 0 only when the defect is fixed)
#   make SAN=1 ...  same targets, built with AddressSanitizer/UBSan and the C library heap
#   make clean

CC      ?= cc
BUILD   ?= build
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
CFLAGS  ?= -O1 -g
CPPFLAGS := -Iinclude -Ikit

ifeq ($(SAN),1)
BUILD   := build-san
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
CPPFLAGS += -DMEM_PASSTHROUGH
endif

LIB_SRCS := src/fwimage.c src/crc32.c kit/mem.c
HEADERS  := $(wildcard include/*.h kit/*.h tests/*.h)
SAMPLES  := $(BUILD)/samples

.PHONY: all run test clean
all: $(BUILD)/fwinfo $(BUILD)/test_fwimage $(SAMPLES)/good.img

$(BUILD)/fwinfo: src/fwinfo.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) src/fwinfo.c $(LIB_SRCS) -o $@

$(BUILD)/test_fwimage: tests/test_fwimage.c $(LIB_SRCS) $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) -Itests tests/test_fwimage.c $(LIB_SRCS) -o $@

$(BUILD)/mksamples: tests/mksamples.c src/crc32.c $(HEADERS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) -Itests tests/mksamples.c src/crc32.c -o $@

$(SAMPLES)/good.img: $(BUILD)/mksamples
	@mkdir -p $(SAMPLES)
	./$(BUILD)/mksamples $(SAMPLES)

# The wrapper script on the flashing station looks at fwinfo's exit status, so show it.
run: all
	@for f in good truncated bitflip; do \
	    echo "$$ ./$(BUILD)/fwinfo $(SAMPLES)/$$f.img"; \
	    ./$(BUILD)/fwinfo $(SAMPLES)/$$f.img; \
	    echo "(exit status $$?)"; \
	done

test: $(BUILD)/test_fwimage
	./$(BUILD)/test_fwimage

clean:
	rm -rf build build-san
