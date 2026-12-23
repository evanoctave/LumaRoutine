# Solution -- The poller that only grows in one building

All output below was captured on Linux x86-64 (g++ 13.3, gdb 15.1, valgrind 3.22). Addresses
differ on your machine.

## 1. Read the numbers

Growth starts with the bad line: 960 blocks and 239 superseded reads per minute, four blocks
per superseded read. `failed` stays 0: with meter 4 silent, three attempts need
100 + 50 + 100 + 100 + 100 = 450 ms, and the site issues a new read every 250 ms, so a request
for meter 4 is always cancelled by its successor before it can give up.

That also explains the bench test. At a 1 s period every read ran to its failure, and was never
superseded. The colleague proved that *the give-up path* is clean, not that timeouts are.

## 2. What valgrind can and cannot say

```
==8740== 244,800 (57,600 direct, 187,200 indirect) bytes in 1,200 blocks are definitely lost in loss record 4 of 4
==8740==    at 0x4846FA3: operator new(unsigned long)
  ... std::make_shared<std::function<void ()>>() (shared_ptr.h:1010)
==8740==    by 0x10C7F7: Poller::read(unsigned char, unsigned short, std::function<void (ReadResult const&)>) (poller.cpp:37)
==8740==    by 0x10A66C: main (site_sim.cpp:28)
==8740==    definitely lost: 57,600 bytes in 1,200 blocks
==8740==    indirectly lost: 187,200 bytes in 3,600 blocks
```

The "direct" block is the shared `std::function` made in `read()`; three more hang off it. The
report names where it was born. Every successful read allocates the same block at the same
line and frees it, so the line itself is not the answer.

## 3. Who still owns a cancelled request?

Stop at the end of `cancel()`: the request is out of `active_`, the timer is cancelled, the
bus transaction abandoned. The local variable should be the only owner.

```
(gdb) break poller.cpp:92
(gdb) run
(gdb) print request
$1 = std::shared_ptr<Poller::Request> (use count 2, weak count 0) = {get() = 0x555555889e70}
(gdb) find /g 0x555555878000, +0x1d000, request._M_ptr
0x555555889f18
0x555555889f78
2 patterns found.
(gdb) call alloc_count_dump()
  ...
  #46133    104 bytes at 0x555555889e60
  #46135     12 bytes at 0x555555889ed0
  #46137     48 bytes at 0x555555889f30
  #46138     40 bytes at 0x555555889f70
```

`...f18` lies in no live block (a leftover of a destroyed closure). `...f78` is inside the
40-byte block `...f70`. Look at it, and at what it points to:

```
(gdb) x/5ag 0x555555889f70
0x555555889f70:	0x7fffffffb5a0	0x555555889e70
0x555555889f80:	0x555555889e60	0x555555889f40
0x555555889f90:	0x555555889f30
(gdb) x/6ag 0x555555889f30
0x555555889f30:	0x555555574a50 <_ZTVSt23_Sp_counted_ptr_inplaceISt8functionIFvvEE...+16>	0x100000001
0x555555889f40:	0x555555889f70	0x0
0x555555889f50:	... <std::_Function_handler<void(), Poller::read(...)::<lambda()> >::_M_manager(...)>	... <..._M_invoke(...)>
```

The 40 bytes at `...f70` are the closure of `*attempt`: `this` (the Poller, on the stack), the
`request` pointer and its control block, and the `attempt` pointer (`...f40`) with its control
block (`...f30`). The block at `...f30` is that control block plus the `std::function`, whose
first word points back to `...f70`. Its counts read `0x100000001`: one strong owner, one weak.
The single strong owner is the closure it contains.

## 4. Root cause

```cpp
auto attempt = std::make_shared<std::function<void()>>();
*attempt = [this, request, attempt] { ... };
```

The closure holds a `shared_ptr` to the `std::function` that stores the closure.
`shared_ptr` counts owners; it does not detect cycles, so the count can never reach zero by
itself. The cycle also keeps the `Request`, its frame buffer and the completion with everything
it captured.

The code knows this and breaks the cycle with `*attempt = nullptr` on success and after the
last failed attempt. `cancel()` is the third way a request ends. It destroys the timer and the
reply handler, which hold references too, and so it looks complete; but it has no handle on
`attempt`, and nothing will ever run that could reset it.

## 5. The fix

`solution/` removes the self-owning object. The attempt becomes a member function,
`start_attempt(request)`; the only closures are those held by the event loop and the bus, so
cancelling those releases everything, on this path and on any path added later.

Alternatives:

- Capture `std::weak_ptr(attempt)` inside `*attempt` and `lock()` it there; the timer and reply
  closures keep the strong references. A small change; the tests accept it.
- Keep a handle to `attempt` for `cancel()` to reset. It must not be a strong `shared_ptr` in
  `Request` (that only builds a second cycle), and every future exit path has to remember it.

Not fixes: replacing the cable (cancel by `forget_device()` or shutdown leaks too), a longer
polling period (hides it), or a periodic restart.

## 6. Prevention

- **Coding rule:** an object must never hold, directly or through its callbacks, a strong
  reference to itself. A lambda that captures the `shared_ptr` which stores it is that case;
  recursive retry loops are the classic source.
- **Review question:** "which statement releases this if the operation is cancelled?" If the
  answer is "a statement inside a callback that will now never run", it leaks.
- **Test:** for each way an operation can end (success, failure, cancel, supersede, shutdown),
  capture a `shared_ptr` token in the completion and assert `use_count() == 1` afterwards.
  Deterministic, portable and needs no leak checker.
- **Tooling:** run that test under AddressSanitizer/LeakSanitizer. No compiler warning is
  emitted for this with `-Wall -Wextra -Wpedantic`.
