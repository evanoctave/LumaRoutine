# Solution: the reload that takes the scheduler with it

## Investigation

`make run`: site A (2 include levels) loads, site B (14 levels, inside the limit of 16) crashes.
gdb (gcc 13.3, x86-64, `-O1 -g`):

```text
Thread 2 "schedsim" received signal SIGSEGV, Segmentation fault.
#0  0x00005555555558f7 in load_file (...) 
#1  0x0000555555556141 in handle_include (depth=12, ..., lineno=3, ...)
#2  load_file (...)
#3  0x0000555555556141 in handle_include (depth=11, ...)
...
#26 load_file (ld=..., name=... "plant.plan", depth=depth@entry=0, ...)
#27 0x0000555555556206 in plan_load (...)
#28 0x00005555555555a3 in reload_worker (arg=...) at src/schedsim.c:99

=> 0x5555555558f7 <load_file+29>:	orq    $0x0,(%rsp)
$1 = (void *) 0x7ffff7f8a228                      (p $sp)
      0x7ffff7f8a000     0x7ffff7f8b000     0x1000        0x0  ---p
      0x7ffff7f8b000     0x7ffff7fab000    0x20000        0x0  rw-p
```

The depth is legal: 13 levels in (depth 0 to 12). `$sp` is in the guard page below the 128 KiB
stack, and the faulting instruction is the stack probe in the function prologue. So each level is
too expensive. `-fstack-usage`:

```text
src/plan.c:258:22:load_file	9376	dynamic,bounded
```

9376 bytes for a function whose visible buffer is `line[1024]`. `handle_include` does not appear:
it was inlined into `load_file`, together with its `joined[PLAN_PATH_MAX]` and
`resolved[PLAN_PATH_MAX]`, 8192 bytes. AddressSanitizer (`make SAN=1 run`) reports the same
`stack-overflow` with the alternating `load_file` / `handle_include` chain.

## Root cause

A local array lives as long as its function's activation. The two path buffers are needed only
while one name is being built, but they stay allocated while the loader recurses into the
included file, so the price is paid once per level: 17 levels x 9376 bytes is about 156 KiB on a
128 KiB stack. Neither factor looks alarming alone: 4 KiB path buffers are a habit from
`PATH_MAX`, and a depth limit of 16 is small. The review question that was never asked is their
product. Note also that `PLAN_MAX_INCLUDE_DEPTH` bounds the recursion correctly and still does not
make the program safe.

## The fix

Move the scratch buffers into `loader_t`, which exists once per load, and keep only the resolved
name per level (`names[17][256]`), because the cycle check needs those. `solution/src/plan.c`:

```text
src/plan.c:263:22:load_file	1184	dynamic,bounded
src/plan.c:301:15:plan_load	12768	static
```

The one frame that does not recurse grew; the one multiplied by 17 shrank from 9376 to 1184
bytes. The deepest case now peaks at about 39 KiB of the 96 KiB budget, and the loader is still
reentrant because nothing became `static`.

## Alternative fixes

* Allocate the loader state (and the buffers) with `malloc` in `plan_load`. Equally good, one
  more error path.
* Do the name building in a separate function that returns before the recursive call. Works only
  if the compiler does not inline it back; that needs `__attribute__((noinline))`, which is a
  GNU extension and an invisible constraint for the next maintainer.
* Replace recursion by an explicit stack of (text cursor, line number, name) with 17 entries.
  Stack use becomes constant.
* `static` buffers would fix the crash and break the documented reentrancy.
* Raising the worker stack hides the problem until the next buffer is added.

## Prevention

* Design rule: for every recursive cycle, write down frame size x maximum depth next to the
  depth constant, and test it.
* `-Wstack-usage=2048` (or `-Wframe-larger-than=2048` in clang) on code that runs on small
  threads flags `load_file` at build time.
* Keep a test that builds the deepest legal input, not only a too-deep one, and runs it on the
  production stack size.
