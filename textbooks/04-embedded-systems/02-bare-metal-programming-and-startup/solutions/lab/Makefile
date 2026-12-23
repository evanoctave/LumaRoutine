# Runs the lab's own Makefile and test harness (../../lab) against this reference solution.
#   make | make test | make run | make inspect | make clean
LAB := ../../lab
TARGETS := all test run inspect gdb-server clean
.PHONY: $(TARGETS)
$(TARGETS):
	$(MAKE) --no-print-directory -C $(LAB) IMPL=$(CURDIR) BUILD=$(CURDIR)/build $@
