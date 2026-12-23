CC      ?= cc
CXX     ?= c++
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion \
           -Wstrict-prototypes -O2 -fno-common
CXXFLAGS ?= -std=c++20 -Wall -Wextra -Wpedantic -Werror
CROSS   ?= arm-none-eabi-
ARMFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -mcpu=cortex-m4 -mthumb -O2

ifeq ($(SAN),1)
CFLAGS += -g -fsanitize=address,undefined -fno-sanitize-recover=all
endif

B := build
PROGS := $(addprefix $(B)/,macro_bugs pp_operators devchan_demo test_devchan \
          linkage_demo c11_features busywait_fixed)

.PHONY: all run test clean headercheck cxxcheck pp dM asm placement symbols \
        demo-volatile demo-common demo-inline demo-const demo-race

all: $(PROGS)

$(B):
	mkdir -p $(B)

$(B)/macro_bugs: macro_bugs.c | $(B)
	$(CC) $(CFLAGS) $< -o $@
$(B)/pp_operators: pp_operators.c | $(B)
	$(CC) $(CFLAGS) $< -o $@
$(B)/c11_features: c11_features.c | $(B)
	$(CC) $(CFLAGS) $< -o $@
$(B)/devchan_demo: devchan_demo.c devchan.c devchan.h | $(B)
	$(CC) $(CFLAGS) devchan_demo.c devchan.c -o $@
$(B)/test_devchan: test_devchan.c devchan.c devchan.h | $(B)
	$(CC) $(CFLAGS) -UNDEBUG test_devchan.c devchan.c -o $@
$(B)/linkage_demo: linkage_main.c counter.c counter.h | $(B)
	$(CC) $(CFLAGS) linkage_main.c counter.c -o $@
$(B)/busywait_fixed: busywait.c | $(B)
	$(CC) $(CFLAGS) -DFIXED $< -o $@

run: all
	@for p in macro_bugs pp_operators devchan_demo linkage_demo c11_features \
	          busywait_fixed; do echo "== $$p"; ./$(B)/$$p || exit 1; done

test: $(B)/test_devchan headercheck cxxcheck
	./$(B)/test_devchan

# Each header must compile when it is the only thing included.
headercheck:
	@for h in devchan.h counter.h; do \
	  echo "#include \"$$h\"" | $(CC) -std=c11 -Wall -Wextra -Wpedantic -Werror \
	    -I. -fsyntax-only -x c - || exit 1; echo "$$h: self-contained"; done

cxxcheck: | $(B)
	$(CC) $(CFLAGS) -c devchan.c -o $(B)/devchan_c.o
	$(CXX) $(CXXFLAGS) $(if $(filter 1,$(SAN)),-fsanitize=address$(comma)undefined) \
	  cxx_include.cpp $(B)/devchan_c.o -o $(B)/cxx_include
	./$(B)/cxx_include
comma := ,

# Look at what the preprocessor produces.
pp:
	$(CC) -std=c11 -E -P expand.c
dM:
	$(CC) -std=c11 -dM -E -x c /dev/null | grep -E '__STDC|__SIZEOF_INT__|__BYTE_ORDER__' | sort

symbols: | $(B)
	$(CC) -std=c11 -O0 -c counter.c -o $(B)/counter.o
	nm $(B)/counter.o

asm: | $(B)
	$(CROSS)gcc $(ARMFLAGS) -S mmio_wait.c -o $(B)/mmio_wait.s
	@grep -vE '^[[:space:]]*(\.(cpu|arch|fpu|eabi|file|text|align|p2align|global|syntax|thumb|type|size|ident|code|section)|@)' $(B)/mmio_wait.s

placement: | $(B)
	$(CROSS)gcc $(ARMFLAGS) -c placement.c -o $(B)/placement.o
	$(CROSS)objdump -t $(B)/placement.o | grep ' O '

# ---- targets below demonstrate bugs on purpose -------------------------------
demo-volatile: | $(B)
	$(CC) -std=c11 -O0 busywait.c -o $(B)/busywait_broken_O0
	$(CC) -std=c11 -O2 busywait.c -o $(B)/busywait_broken_O2
	-./$(B)/busywait_broken_O0
	-./$(B)/busywait_broken_O2

demo-common: | $(B)
	$(CC) -std=c11 -fcommon dup_a.c dup_b.c -o $(B)/dup && ./$(B)/dup && echo "-fcommon: linked silently"
	-$(CC) -std=c11 -fno-common dup_a.c dup_b.c -o $(B)/dup

demo-inline: | $(B)
	-$(CC) -std=c11 -O0 inline_main.c -o $(B)/inline_demo

demo-const:
	-$(CC) -std=c11 -Wpedantic -Werror -fsyntax-only not_constant.c

demo-race: | $(B)
	$(CC) -std=c11 -O2 -pthread volatile_race.c -o $(B)/volatile_race
	./$(B)/volatile_race
	./$(B)/volatile_race

clean:
	rm -rf $(B)
