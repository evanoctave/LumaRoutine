---
id: kb-make-essentials
title: "Make essentials"
type: note
domain: toolchain
tags: [toolchain, make, build]
difficulty: 2
status: draft
prerequisites: [kb-compilation-pipeline]
next: [kb-cmake-essentials]
verified: false
updated: 2026-12-23
aliases: ["GNU Make", "Makefile"]
sources: [tb-3-08-build-systems-make-and-cmake]
---

# Make essentials

Make rebuilds a **target** when any of its **prerequisites** is newer, by running the **recipe**. A Makefile is a dependency graph, not a script.

```make
CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -g
SRCS    := $(wildcard *.c)
OBJS    := $(SRCS:%.c=build/%.o)
DEPS    := $(OBJS:.o=.d)

.PHONY: all clean
all: build/app

build/app: $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: %.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

build:
	mkdir -p $@

clean:
	rm -rf build

-include $(DEPS)
```

| Symbol | Meaning |
|---|---|
| `$@` | target |
| `$<` | first prerequisite |
| `$^` | all prerequisites, duplicates removed |
| `:=` / `=` | expand now / expand at each use |
| `?=` | set only if not already set |
| `\| dir` | order-only prerequisite: must exist, timestamp ignored |

`-MMD -MP` writes header dependencies into `.d` files so that editing a header rebuilds the right objects.

```sh
make -j8          # parallel
make -n           # print commands without running
make --trace      # why each target ran (GNU Make 4.0+)
make -p           # dump rules and variables
make CFLAGS=-O2   # command line overrides the Makefile
```

## Pitfalls

- Recipes must start with a tab character, not spaces (`missing separator`).
- Each recipe line runs in its own shell: `cd sub` on one line does not affect the next.
- Forgetting `.PHONY`: a file called `clean` stops the target running.
- Changing flags does not rebuild anything, since no file changed. Run `make clean`, or make objects depend on the Makefile.
- A missing prerequisite "works" serially and fails with `-j`.
- macOS ships an old GNU Make (3.81), so newer features are not available there by default.

## Related

- [[snippet-makefile-skeleton]]
- [[sheet-make-syntax]]
- [[cmake-essentials]]
- [[compilation-pipeline]]
- [[continuous-integration]]
