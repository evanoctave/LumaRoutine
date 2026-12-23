# Runs the lab's acceptance tests against the reference solution.
BUILD := $(CURDIR)/build

test:
	$(MAKE) -C ../../lab test IMPL=../solutions/lab BUILD=$(BUILD)

clean:
	rm -rf $(BUILD)

.PHONY: test clean
