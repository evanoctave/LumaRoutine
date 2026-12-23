# Telemetry gateway receive path: frame codec, traffic counters, bench load generator, tests.
#
#   make            build build/gwsim
#   make run        run the bench load generator (4 workers) and compare its totals with the
#                   gateway's own counters
#   make test       functional checks + load check; then the same checks again in a
#                   ThreadSanitizer build when the compiler supports one
#                   (exit status 0 only when everything passes)
#   make SAN=1 ...  AddressSanitizer + UBSan build        make TSAN=1 ...  ThreadSanitizer build
#   make clean
CC       ?= cc
CFLAGS   ?= -O2 -g
CSTD     := -std=c11
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L
THREADS  := -pthread
TSANFLAGS := -fsanitize=thread -fno-omit-frame-pointer
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
endif
ifeq ($(TSAN),1)
SANFLAGS := $(TSANFLAGS)
endif

BUILD := build
SRCS  := src/gw_frame.c src/gw_stats.c src/gw_ingest.c
HDRS  := $(wildcard include/*.h)
COMPILE = $(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) $(THREADS)

.PHONY: all run test test-tsan clean
all: $(BUILD)/gwsim

$(BUILD)/gwsim: $(SRCS) src/gw_sim.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SANFLAGS) $(SRCS) src/gw_sim.c -o $@

$(BUILD)/test_stats: $(SRCS) tests/test_stats.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SANFLAGS) $(SRCS) tests/test_stats.c -o $@

$(BUILD)/test_stats_tsan: $(SRCS) tests/test_stats.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(TSANFLAGS) $(SRCS) tests/test_stats.c -o $@

run: $(BUILD)/gwsim
	$(BUILD)/gwsim 4 500000

# Second pass under ThreadSanitizer. It is skipped (with a note) when this compiler cannot
# build or start a ThreadSanitizer program, so the result never depends on a tool you lack.
test-tsan:
	@mkdir -p $(BUILD)
	@if printf 'int main(void){return 0;}\n' | $(CC) -x c - $(TSANFLAGS) -o $(BUILD)/tsan_probe 2>/dev/null \
	    && $(BUILD)/tsan_probe 2>/dev/null; then \
	    $(MAKE) --no-print-directory $(BUILD)/test_stats_tsan && \
	    echo "--- ThreadSanitizer pass" && \
	    TSAN_OPTIONS="halt_on_error=1 exitcode=66" $(BUILD)/test_stats_tsan quick; \
	else \
	    echo "note: $(CC) cannot build or run a ThreadSanitizer program here; sanitizer pass skipped"; \
	fi

test: $(BUILD)/test_stats
	$(BUILD)/test_stats
	@$(MAKE) --no-print-directory test-tsan

clean:
	rm -rf $(BUILD)
