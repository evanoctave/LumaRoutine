# fwscan -- release-archive scanner for firmware image files.
#
#   make            build everything into build/
#   make run        build a 300-image archive and scan it the way the nightly job does,
#                   with the descriptor limit lowered to 64 so the symptom shows at once
#   make test       run the tests; exit status 0 only when every check passes
#   make SAN=1 ...  same, built with AddressSanitizer + UBSan (investigation aid)
#   make clean

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
OPT     ?= -O0 -g
# opendir, mkdtemp, getrlimit... are POSIX, not ISO C: ask for POSIX.1-2008 explicitly.
CFLAGS  := $(CSTD) $(WARN) $(OPT) -D_POSIX_C_SOURCE=200809L -Iinclude -Ikit
LDFLAGS :=

ifeq ($(SAN),1)
CFLAGS  += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

BUILD   := build
ARCHIVE := $(BUILD)/archive
LIB     := src/image.c src/scan.c src/crc32.c kit/fio.c kit/memtrack.c
HDRS    := $(wildcard include/*.h kit/*.h tests/*.h)

.PHONY: all run test clean

all: $(BUILD)/fwscan $(BUILD)/test_scan $(BUILD)/mkarchive

$(BUILD)/fwscan: src/main.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ src/main.c $(LIB) $(LDFLAGS)

$(BUILD)/test_scan: tests/test_scan.c $(LIB) $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -Itests -o $@ tests/test_scan.c $(LIB) $(LDFLAGS)

$(BUILD)/mkarchive: tools/mkarchive.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tools/mkarchive.c $(LDFLAGS)

run: $(BUILD)/fwscan $(BUILD)/mkarchive
	@rm -rf $(ARCHIVE) && mkdir -p $(ARCHIVE)
	$(BUILD)/mkarchive $(ARCHIVE) 300
	@echo "--- nightly job: fwscan -q archive > nightly.log (descriptor limit 64) ---"
	@ulimit -n 64; $(BUILD)/fwscan -q $(ARCHIVE) > $(BUILD)/nightly.log; echo "exit status: $$?"
	@echo "--- first 6 and last 3 lines of nightly.log ---"
	@head -n 6 $(BUILD)/nightly.log; echo "  [...]"; tail -n 3 $(BUILD)/nightly.log

test: $(BUILD)/test_scan
	$(BUILD)/test_scan

clean:
	rm -rf $(BUILD)
