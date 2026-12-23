# Conveyor drive: fault table, black-box recorder, lock-free ring, simulation, tests.
#
#   make            build build/drivesim
#   make run        run control loop, supervisor and logger as threads and audit the log
#   make test       recorder test, then the same again under ThreadSanitizer when available
#                   (exit status 0 only when everything passes)
#   make SAN=1 ...  AddressSanitizer + UBSan        make TSAN=1 ...  ThreadSanitizer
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
SRCS  := src/evring.c src/faults.c src/recorder.c
HDRS  := $(wildcard include/*.h)
COMPILE = $(CC) $(CSTD) $(WARN) $(CFLAGS) $(CPPFLAGS) $(THREADS)

.PHONY: all run test test-tsan clean
all: $(BUILD)/drivesim

$(BUILD)/drivesim: $(SRCS) src/drive.c src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SANFLAGS) $(SRCS) src/drive.c src/main.c -o $@

$(BUILD)/test_recorder: $(SRCS) tests/test_recorder.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(SANFLAGS) $(SRCS) tests/test_recorder.c -o $@

$(BUILD)/test_recorder_tsan: $(SRCS) tests/test_recorder.c $(HDRS)
	@mkdir -p $(BUILD)
	$(COMPILE) $(TSANFLAGS) $(SRCS) tests/test_recorder.c -o $@

run: $(BUILD)/drivesim
	$(BUILD)/drivesim

# Second pass under ThreadSanitizer. It is skipped (with a note) when this compiler cannot
# build or start a ThreadSanitizer program, so the result never depends on a tool you lack.
test-tsan:
	@mkdir -p $(BUILD)
	@if printf 'int main(void){return 0;}\n' | $(CC) -x c - $(TSANFLAGS) -o $(BUILD)/tsan_probe 2>/dev/null \
	    && $(BUILD)/tsan_probe 2>/dev/null; then \
	    $(MAKE) --no-print-directory $(BUILD)/test_recorder_tsan && \
	    echo "--- ThreadSanitizer pass" && \
	    TSAN_OPTIONS="halt_on_error=1 exitcode=66" $(BUILD)/test_recorder_tsan; \
	else \
	    echo "note: $(CC) cannot build or run a ThreadSanitizer program here; sanitizer pass skipped"; \
	fi

test: $(BUILD)/test_recorder
	$(BUILD)/test_recorder
	@$(MAKE) --no-print-directory test-tsan

clean:
	rm -rf $(BUILD)
