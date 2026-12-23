# Solution: the rule that takes the gateway down

## Investigation

`make run` dies on rule 5, a line of 6010 bytes. Under gdb (gcc 13.3, x86-64, `-O1 -g`):

```text
Thread 2 "gwsim" received signal SIGSEGV, Segmentation fault.
parse_primary (p=p@entry=0x7ffff7fa9c00) at src/filter.c:185
185	        next_token(p);
#0  parse_primary (p=p@entry=0x7ffff7fa9c00) at src/filter.c:185
#1  0x0000555555555f09 in parse_cmp (p=0x7ffff7fa9c00) at src/filter.c:216
#2  parse_not (p=p@entry=0x7ffff7fa9c00) at src/filter.c:235
#3  0x0000555555555da6 in parse_and (p=p@entry=0x7ffff7fa9c00) at src/filter.c:253
#4  0x0000555555555dfb in parse_or (p=p@entry=0x7ffff7fa9c00) at src/filter.c:267
#5  0x0000555555555ea3 in parse_primary (p=p@entry=0x7ffff7fa9c00) at src/filter.c:186
...
```

The same five lines repeat. `bt -6` shows where it ends:

```text
#2360 0x000055555555604c in filter_compile (out=..., text=... '(' <repeats 200 times>..., ...
#2361 0x00005555555554b2 in worker_main (arg=0x7fffffffb5e0) at src/gwsim.c:72
#2362 0x00007ffff7c9c874 in start_thread (arg=<optimized out>) at ./nptl/pthread_create.c:447
```

So: about 2360 frames, and a rule that begins with hundreds of `(`. The stack pointer and the
mappings (`p $sp`, `info proc mappings`):

```text
      0x7ffff7f9a000     0x7ffff7f9b000     0x1000        0x0  ---p
      0x7ffff7f9b000     0x7ffff7fab000    0x10000        0x0  rw-p
$1 = (void *) 0x7ffff7f9b000
```

`sp` sits exactly on the lowest address of the 64 KiB (`0x10000`) read/write region. The next
push goes into the `---p` guard page below it, and the kernel delivers SIGSEGV. AddressSanitizer
(`make SAN=1 run`) names it directly:

```text
==5823==ERROR: AddressSanitizer: stack-overflow on address 0x7f7c2f6e1fe8 (... T1)
    ...
    #7 0x55d7e18c8923 in parse_not src/filter.c:233
    #8 0x55d7e18c8381 in parse_and src/filter.c:253
    #9 0x55d7e18c843d in parse_or src/filter.c:267
    #10 0x55d7e18c86e2 in parse_primary src/filter.c:186
```

How much does one parenthesis cost? `-fstack-usage`:

```text
src/filter.c:170:12:parse_primary	32	static
src/filter.c:232:12:parse_not	32	static      (parse_cmp is inlined into it)
src/filter.c:251:12:parse_and	32	static
src/filter.c:265:12:parse_or	32	static
```

128 bytes per `(`, so a 64 KiB stack is gone after about 500 of them. Each costs the sender one
byte.

## Root cause

Recursive descent turns the nesting of the input into nesting of function calls. Automatic
storage is a fixed-size region (here 64 KiB, chosen at `pthread_create`), C gives no portable way
to ask how much is left, and running off the end is undefined behaviour. So the maximum recursion
depth must be a property of the program, and here it was a property of the input.

The code looks bounded because of the node pool: `node_new` refuses the 65th node, and a run of
`!` is stopped by it because `parse_not` takes its node *before* recursing. Parentheses create no
node. The recursion `parse_primary -> parse_or -> parse_and -> parse_not -> parse_primary` never
touches the pool, so nothing counts it.

## The fix

Count open parentheses in the parser and refuse the rule beyond `FILTER_MAX_DEPTH` (32), with its
own status code (`solution/src/filter.c`, `solution/include/filter.h`). The bound on stack use is
now 32 x 128 bytes plus a constant: the worst test case peaks at 10472 bytes of 65536.

## Alternative fixes

* One depth counter for all recursive entry points (incremented in `parse_not`). More robust if
  the grammar grows.
* Replace recursion by an explicit stack of pending operators (shunting-yard) with a fixed array.
  It removes the question entirely, at the price of less readable code; it still needs a limit.
* Skip redundant parentheses iteratively. It handles `((((x))))` but not `(1 && (1 && (...`,
  so on its own it is not a fix.
* A larger thread stack only raises the number of bytes an attacker has to send.

## Prevention

* Coding rule: no recursion whose depth depends on input without an explicit, tested maximum
  (MISRA C:2012 Rule 17.2 forbids recursion altogether).
* Review question: "for every cycle in the call graph, which variable bounds it, and who sets it?"
* Test: feed every parser deeply nested input on a deliberately small thread stack, as
  `tests/small_stack.h` does.
* Fuzz parsers of network input (libFuzzer with `-max_len` large enough to reach deep nesting).
* `-fstack-usage` gives per-frame sizes; multiply by the maximum depth and compare with the
  thread's stack in the design review.
