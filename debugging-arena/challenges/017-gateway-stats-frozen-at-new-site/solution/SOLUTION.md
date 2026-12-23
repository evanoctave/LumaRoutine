# Solution — dbg-017 Same channels, new site, and most of the statistics stay at zero

Everything below was run on Linux x86-64 (glibc 2.39) with gcc 13.3, gdb 15.1 and
Valgrind; the clang 18 build behaves the same.

## 1. What the symptom says

* Same statements, different order, different result: the defect depends on the order of
  operations, not on the data.
* `0 sample(s) without a route` and `300 sample(s) accepted`: `gw_ingest()` found a route for
  every sample and called `chan_record()` on *something*. The samples were accounted
  somewhere — just not where `gw_print_stats()` looks.
* Exactly the first eight channels are affected. `REG_INITIAL_CAPACITY` in
  `src/chan_registry.c` is 8. A boundary in the symptom that matches a capacity constant in
  the code is rarely a coincidence.

## 2. Ask a memory checker

The site build has no sanitizer, so the write to dead memory is silent. Under ASan it is not
(`make SAN=1 run`, shortened to the lines that matter):

```text
==7843==ERROR: AddressSanitizer: heap-use-after-free on address 0x513000000058 ...
READ of size 4 at 0x513000000058 thread T0
    #0 0x55cfd0ec9475 in chan_record src/chan_registry.c:88
    #1 0x55cfd0ecaeec in gw_ingest src/gateway.c:114
    #2 0x55cfd0ecd5d7 in replay src/main.c:24
    #3 0x55cfd0ecddc7 in main src/main.c:65

0x513000000058 is located 24 bytes inside of 384-byte region [0x513000000040,0x5130000001c0)
freed by thread T0 here:
    #0 0x7f63226fc778 in realloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:85
    #1 0x55cfd0ec8a99 in reg_reserve src/chan_registry.c:30
    #2 0x55cfd0ec8d0b in reg_add src/chan_registry.c:53
    #3 0x55cfd0ec9ea1 in gw_add_channel src/gateway.c:60
    #4 0x55cfd0ecba73 in apply_statement src/gateway.c:158
    #5 0x55cfd0ecbe8d in gw_load_config src/gateway.c:186
    #6 0x55cfd0ecda6a in main src/main.c:50

previously allocated by thread T0 here:
    #0 0x7f63226fc778 in realloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:85
    #1 0x55cfd0ec8a99 in reg_reserve src/chan_registry.c:30
    ...
```

Read as a timeline:

1. *allocated*: `reg_reserve()` obtained a 384-byte block. `sizeof(channel_t)` is 48 and
   8 × 48 = 384: this is the registry's first array, room for eight channels.
2. *freed*: a later `reg_reserve()` — called from `gw_add_channel()` while the configuration
   was being loaded — passed that block to `realloc`, which moved the array and released the
   old block.
3. *access*: during the replay `gw_ingest()` handed `chan_record()` a pointer 24 bytes into
   the released block. Offset 24 is the `samples` field of the first `channel_t`.

Valgrind tells the same story without recompiling and also shows the *writes*:

```text
==7667== Invalid read of size 4
==7667==    at 0x109758: chan_record (chan_registry.c:88)
==7667==    by 0x109BE0: gw_ingest (gateway.c:114)
==7667==  Address 0x4a7d338 is 24 bytes inside a block of size 384 free'd
==7667==    at 0x484DB80: realloc (in /usr/libexec/valgrind/vgpreload_memcheck-amd64-linux.so)
==7667==    by 0x1094CA: reg_reserve (chan_registry.c:30)
==7667==    by 0x1095D8: reg_add (chan_registry.c:53)
==7667==    by 0x10990B: gw_add_channel (gateway.c:60)
...
==7667== Invalid write of size 4
==7667==    at 0x109772: chan_record (chan_registry.c:89)
```

## 3. Confirm with gdb where the pointers point

When does the array move?

```console
$ gdb -q build/gwstats
(gdb) break gw_add_route
(gdb) run data/site_b.conf data/capture.txt
Breakpoint 1, gw_add_route (gw=0x55555555a2a0, source_id=257, channel_name=0x7fffffffb47f "boiler_in") at src/gateway.c:82
(gdb) print gw->reg.items
$1 = (channel_t *) 0x55555555b4d0
(gdb) continue 7
Breakpoint 1, gw_add_route (gw=0x55555555a2a0, source_id=770, channel_name=0x7fffffffb47f "fuel_flow") at src/gateway.c:82
(gdb) print gw->reg.items
$2 = (channel_t *) 0x55555555b4d0
(gdb) continue
Breakpoint 1, gw_add_route (gw=0x55555555a2a0, source_id=771, channel_name=0x7fffffffb47f "air_flow") at src/gateway.c:82
(gdb) print gw->reg.items
$3 = (channel_t *) 0x55555555b6f0
(gdb) print gw->reg.capacity
$4 = 16
```

The array sits at `0x55555555b4d0` for the first eight routes and at `0x55555555b6f0` from the
ninth channel (`air_flow`) on. Now compare what the routes hold at the end of the run:

```console
(gdb) break gw_print_stats
(gdb) run data/site_b.conf data/capture.txt
(gdb) print gw->reg
$1 = {items = 0x55555555b6f0, count = 10, capacity = 16}
(gdb) print gw->reg.items + gw->reg.count
$2 = (channel_t *) 0x55555555b8d0
(gdb) print gw->routes[0]
$3 = {source_id = 257, chan = 0x55555555b4d0}
(gdb) print gw->routes[7]
$4 = {source_id = 770, chan = 0x55555555b620}
(gdb) print gw->routes[8]
$5 = {source_id = 771, chan = 0x55555555b870}
(gdb) print gw->routes[9]
$6 = {source_id = 1025, chan = 0x55555555b8a0}
(gdb) print *gw->routes[1].chan
$7 = {name = "boiler_out\000\000\000\000\000", unit = "degC\000\000\000", samples = 30, last = 89845, min = 86001, max = 89995, sum = 2649132}
(gdb) print gw->reg.items[1]
$8 = {name = "boiler_out\000\000\000\000\000", unit = "degC\000\000\000", samples = 0, last = 0, min = 0, max = 0, sum = 0}
```

The live array is `[0x55555555b6f0, 0x55555555b8d0)`. Routes 8 and 9 point into it. Routes
0–7 point into `[0x55555555b4d0, …)` — the *old* array. `$7` and `$8` are "the same channel"
twice: the copy in the dead block received all 30 samples, the copy the report prints from
received none. That is where the 240 samples went (task 2).

On this glibc the dead block was not reused during the run, so the writes went unnoticed.
That is luck, not behaviour you can rely on: as soon as the allocator hands those 384 bytes
to someone else, the statistics code scribbles over an unrelated object — or over the
allocator's own bookkeeping, which is the "corrupted" abort the integrator saw.

## 4. Root cause

`gw_add_route()` resolves the channel once and stores its **address** in the route:

```c
typedef struct {
    uint16_t   source_id;
    channel_t *chan;          /* points INTO reg->items */
} route_t;
```

`reg->items` is a dynamic array managed with `realloc`. The rule (C11 7.22.3.5): `realloc`
*deallocates the old object* and returns a pointer to a new object that has the same
contents; the new object may or may not have the same address. After a successful call that
moved the block, every pointer into the old block — to its start or to any element — is
indeterminate, and using it is undefined behaviour (C11 6.2.4 paragraph 2: the value of a
pointer becomes indeterminate when the object it points to reaches the end of its lifetime).

The registry itself handles this correctly (`reg->items = items`). The gateway kept eight
private copies of addresses inside the block, and nothing updates those.

Why the factory configuration never failed: it defines all ten channels first. The array
grows from 8 to 16 while the route table is still empty; every route is created afterwards
and points into the final array. The generated file creates eight routes, *then* the ninth
channel triggers the growth. The defect has been in the code from the first day; only the
order of statements kept it asleep. (A hot reconfiguration that adds a channel to a running
gateway hits it with either file.)

## 5. The fix

A route must remember something that stays true when the array moves. The channel's index
does (`solution/src/gateway.c`, `solution/src/chan_registry.c`, `solution/include/chan_registry.h`):

```c
typedef struct {
    uint16_t source_id;
    size_t   chan_index;
} route_t;
...
    channel_t *ch = reg_get(&gw->reg, gw->routes[pos].chan_index);   /* resolved now, used now */
    chan_record(ch, value_milli);
```

`reg_index_of()` and `reg_get()` are two small additions to the registry, and its header now
states the lifetime rule in words. This is correct because indices are assigned in creation
order and channels are never removed or reordered, so index *i* names the same channel
forever, and `reg_get()` computes the address from the array's *current* base on every call.
The pointer it returns is used immediately and never stored. The hot path stays free of string
comparisons (one bounds check and one addition).

```console
$ make test
...
run  channel_route_pairs_large
ok   channel_route_pairs_large
5885 checks, 0 failed
$ make run        # second table, site_b.conf
boiler_in       degC         30      63.235      60.501      63.496      62.106
boiler_out      degC         30      89.845      86.001      89.995      88.304
...
```

Also checked: `make CC=clang test` passes, and `make CC=clang SAN=1 run` prints both tables
without a report.

## 6. Alternative fixes

| Fix | Verdict |
|---|---|
| Store the channel **name** in the route and call `reg_find()` per sample | Correct, but puts a linear search with `strcmp` on the per-sample path. |
| Make the registry an array of **pointers** to individually allocated `channel_t` (`channel_t **items`) | Correct: the pointer array may move, the records never do, so `channel_t *` becomes a stable handle. Costs one allocation per channel and worse locality; a common and good design when callers need to hold pointers. |
| Allocate channels from a chunked pool / linked list of blocks | Correct for the same reason. |
| After every growth, walk the route table and re-point each route (`new_base + (old_ptr - old_base)`) | Works if done inside the gateway right after `reg_add()`, but it couples two modules through pointer arithmetic on a dead block's address and is easy to forget for the next structure that caches a `channel_t *`. |
| Reserve a large fixed capacity up front | Not a fix: it moves the cliff (and the rules forbid a fixed limit). |
| Tell the field engineers to write channels first | Not a fix: it leaves undefined behaviour one hot-reconfiguration away. |

## Prevention

* **Coding rule:** never keep a pointer (or iterator, or reference) to an element of a
  container that can reallocate, across any call that can add to that container. Hold an
  index or an id; turn it into a pointer at the point of use. The same rule applies to
  `std::vector` in C++ and to any arena that compacts.
* **API rule:** a function that returns a pointer into growable storage must say in its
  header how long the pointer is valid. `reg_add()`/`reg_find()` returned `channel_t *`
  without a word about lifetime; that invited the caller to store it.
* **Review question:** "This struct stores a pointer — who owns the target, and what can make
  the target move or die while this struct is alive?"
* **Test:** unit tests must exercise growth *between* operations, not only "fill, then use".
  `growth_while_running` and `channel_route_pairs_*` in `tests/test_gateway.c` do that; the
  original tests only covered the factory order. A cheap trick for such tests: make the
  initial capacity 1 in test builds so that every append moves the block.
* **Tooling:** run the test-suite under AddressSanitizer (`-fsanitize=address`) in CI — it
  makes `realloc` move the block every time and poisons the old one, so this bug fails on the
  first run instead of after two years. Valgrind memcheck finds it in an unmodified binary.
  No compiler warning catches it; `clang --analyze` and `gcc -fanalyzer` do not track a
  pointer through a second data structure either (unverified for newer versions).
