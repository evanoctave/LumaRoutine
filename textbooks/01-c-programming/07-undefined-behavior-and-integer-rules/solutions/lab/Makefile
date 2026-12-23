# Runs the lab's own tests against the reference solution.
#   make test      make strict
LAB := ../../lab
ARGS := SRC=../solutions/lab/integer_bugs.c BUILD=build/reference/$(notdir $(CC))

test:
	$(MAKE) -C $(LAB) test $(ARGS)

strict:
	$(MAKE) -C $(LAB) strict $(ARGS)

clean:
	$(MAKE) -C $(LAB) clean

.PHONY: test strict clean
