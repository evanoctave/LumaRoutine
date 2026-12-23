# dlreport - session summary for the DL-4 data logger (host tool)
#
#   make            build build/dlreport
#   make run        print the summary of data/bench_0412.log (shows the reported symptom)
#   make test       build and run the unit tests (exit status 0 only when they all pass)
#   make SAN=1 ...  same, with AddressSanitizer + UndefinedBehaviorSanitizer
#   make clean
CC       ?= cc
CFLAGS   ?= -O0 -g
CSTD     := -std=c11
WARN     := -Wall -Wextra -Wpedantic -Werror
CPPFLAGS := -Iinclude
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

BUILD := build
SRCS  := src/timefmt.c src/session.c src/report.c
HDRS  := $(wildcard include/*.h)

.PHONY: all run test clean
all: $(BUILD)/dlreport

$(BUILD)/dlreport: $(SRCS) src/main.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) src/main.c -o $@

$(BUILD)/test_report: $(SRCS) tests/test_report.c $(HDRS)
	@mkdir -p $(BUILD)
	$(CC) $(CSTD) $(WARN) $(CFLAGS) $(SANFLAGS) $(CPPFLAGS) $(SRCS) tests/test_report.c -o $@

run: $(BUILD)/dlreport
	$(BUILD)/dlreport data/bench_0412.log

test: $(BUILD)/test_report
	$(BUILD)/test_report

clean:
	rm -rf $(BUILD)
