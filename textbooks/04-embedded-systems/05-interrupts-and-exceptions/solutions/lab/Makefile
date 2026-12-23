# Run the lab's own harness against the reference implementation.
.PHONY: all test clean
all test:
	$(MAKE) -C ../../lab $@ IMPL=../solutions/lab/events.c BUILD=build-solution
clean:
	$(MAKE) -C ../../lab clean BUILD=build-solution
