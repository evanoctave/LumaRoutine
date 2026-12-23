# Solution: the long oven that only warms its far end

## Investigation

### 1. Reproduce

`make run` gives zones 1 to 4 with `control steps 0` and zones 5 and 6 with 1800. `make run4`
is fine. The number four appears once in the code: `kStandardZones`, the capacity the bank
reserves. That is a correlation to explain, not yet a cause.

### 2. Ask the sanitizer

The simulator is built without instrumentation, so build a second copy with it:

```console
$ make BUILD=build-asan CXXFLAGS="-O1 -g -fsanitize=address" build-asan/oven_sim
$ ASAN_OPTIONS=detect_leaks=0 build-asan/oven_sim 6
==2210==ERROR: AddressSanitizer: heap-use-after-free on address 0x513000000068 ...
READ of size 8 at 0x513000000068 thread T0
    #0 0x5639a26f699f in Zone::control_step() src/zone.cpp:67
    #1 0x5639a26f6a67 in operator() src/zone.cpp:16
    ...
    #6 ... in Scheduler::advance(...) src/scheduler.cpp:50
    #7 0x5639a26f1236 in main src/oven_sim.cpp:70

0x513000000068 is located 40 bytes inside of 384-byte region [0x513000000040,0x5130000001c0)
freed by thread T0 here:
    #0 ... in operator delete(void*, unsigned long)
    ...
    #5 ... std::vector<Zone, ...>::_M_realloc_insert<...>  /usr/include/c++/13/bits/vector.tcc:519

previously allocated by thread T0 here:
    ...
    #5 ... std::vector<Zone, ...>::reserve(unsigned long)
    #6 ... in HeaterBank::HeaterBank(Scheduler&) src/heater_bank.cpp:8
```

The three stacks read as one sentence: the block reserved for four zones in the constructor was
released when `add_zone` grew the vector, and a scheduled control step still reads from it.
384 bytes is four zones of 96 bytes.

### 3. See whose address the tasks hold

In a `-O0 -g` build, stopped after all zones are added. The lambda `[this]` is small enough to be
stored inside `std::function` itself, so the first word of each `fn` is the captured pointer.
The loop prints, per zone, the captured pointer and then the zone's current address:

```console
(gdb) p bank.zones_._M_impl._M_start
$1 = (std::_Vector_base<Zone, std::allocator<Zone> >::pointer) 0x5555555755f0
(gdb) p scheduler.tasks_._M_impl._M_finish - scheduler.tasks_._M_impl._M_start
$2 = 6
(gdb) p/x {void*}&scheduler.tasks_._M_impl._M_start[$i].fn      # then &bank.zones_[...]
$3 = 0x5555555752b0        $4 = 0x5555555755f0       zone 0: differ
$5 = 0x555555575310        $6 = 0x555555575650       zone 1: differ
$7 = 0x555555575370        $8 = 0x5555555756b0       zone 2: differ
$9 = 0x5555555753d0        $10 = 0x555555575710      zone 3: differ
$11 = 0x555555575770       $12 = 0x555555575770      zone 4: same
$13 = 0x5555555757d0       $14 = 0x5555555757d0      zone 5: same
(gdb) break Zone::control_step
(gdb) continue
Breakpoint 2, Zone::control_step (this=0x5555555752b0) at src/zone.cpp:65
(gdb) p this
$15 = (Zone * const) 0x5555555752b0
(gdb) p this->task_
$16 = 0
```

(The two columns and the right-hand notes are laid out by hand; the values are as printed.)

`task_ == 0` is the clincher: 0 is `kNoTask`, the value the move constructor leaves behind in a
moved-from zone. The scheduler is faithfully driving the four dead originals.

## Root cause

```cpp
task_ = scheduler_->every(kControlPeriod, [this] { control_step(); });   // src/zone.cpp
```

A lambda that captures `this` captures a pointer value, not "the zone". The closure does not
extend the object's lifetime and is not updated when the object's contents move elsewhere.

`std::vector` keeps its elements contiguous, so growing past `capacity()` allocates a new block,
move-constructs the elements into it, destroys the originals and frees the old block; every
pointer and reference to an element is invalidated ([vector.capacity]). The hand-written move
constructor dutifully transferred the task *id*, so destructors still cancelled the right tasks
and `task_count()` was correct, but the closure inside the scheduler went on pointing at the old
storage. Calling a member function through it is undefined behaviour.

Why it looked like "the loop never runs" instead of a crash: the freed block was not reused. The
sensor and scheduler pointers in the ghosts were still intact, so each ghost read its
thermocouple, computed a duty and counted the step, in memory nobody reads. The real zones kept
duty 0. A different allocation pattern would have turned the same bug into random corruption.

It survived the four-zone product because `reserve(4)` meant no reallocation ever happened. The
comment there was about avoiding allocation; nobody knew it was also load-bearing.

## Fix

`solution/`: the bank stores `std::vector<std::unique_ptr<Zone>>`, so growth relocates pointers
while each zone stays where it was constructed, and `Zone` deletes its move operations, so the
compiler now rejects any code that would relocate a zone. Both halves matter: the first repairs
this caller, the second stops the next one.

## Alternative fixes

* `std::deque<Zone>`: `emplace_back` on a deque does not move existing elements. Smallest diff,
  but `Zone` stays movable with a move that silently breaks its own task, and `erase` in the
  middle would bring the bug back.
* Keep `Zone` movable and put the loop state in a `std::unique_ptr<State>`; capture the `State*`.
  The address the closure holds then survives moves. Move assignment must cancel the old task
  before the old state is destroyed.
* Re-register the task in the move constructor and assignment. It works, but `std::function`
  construction can throw inside a `noexcept` move, and it changes task order.
* A large `reserve()` is not a fix: it moves the limit, and the bank promises none.

## Prevention

* Coding rule: a type that hands out `this` (callbacks, ISR tables, intrusive lists) deletes its
  copy and move operations, or explains in a comment how it re-points every holder.
* Review question for every lambda that outlives the statement it appears in: "what does each
  capture point to, and who guarantees it is still there when this runs?"
* Review question for every hand-written move constructor: "who else knows my address?"
* Test with more elements than any capacity hint in the code, under AddressSanitizer. The
  existing tests stopped at the standard oven's four zones.
* Keep a sanitizer build of the simulator in CI. clang-tidy and `-Wdangling-reference` are not a
  safety net here: the compiler accepts this code without a warning.
