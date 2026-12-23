# Solution to exercise 6: runs the exercise's own Makefile and main.c with the repaired files.
#   make | make test | make inspect | make clean
EX := ../../examples/05-broken-startup
TARGETS := all test inspect clean
.PHONY: $(TARGETS)
$(TARGETS):
	$(MAKE) --no-print-directory -C $(EX) SRC_LD=$(CURDIR)/fixed.ld \
	    SRC_STARTUP=$(CURDIR)/fixed_startup.c BUILD=$(CURDIR)/build $@
