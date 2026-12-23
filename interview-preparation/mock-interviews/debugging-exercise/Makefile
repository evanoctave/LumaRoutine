CC     ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O0
ifeq ($(SAN),1)
CFLAGS += -fsanitize=address,undefined -fno-sanitize-recover=all
endif
SRC ?= telemetry.c
BIN ?= telemetry

.PHONY: all run test clean solution-test
all: $(BIN)

$(BIN): main.c $(SRC) telemetry.h
	$(CC) $(CFLAGS) -I. -o $@ main.c $(SRC)

run: $(BIN)
	-./$(BIN)

test: $(BIN)
	./$(BIN)

solution-test:
	$(MAKE) -B test SRC=solution/telemetry.c BIN=telemetry-solution

clean:
	rm -f telemetry telemetry-solution
