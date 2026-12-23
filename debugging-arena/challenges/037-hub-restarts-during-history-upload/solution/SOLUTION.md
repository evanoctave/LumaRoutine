# Solution: the hub that restarts while sensors catch up

## Investigation

`make run`: chunks of 1024 and 40000 bytes are archived, the first chunk of 61440 bytes kills the
process. Size-dependent, no recursion involved. Under gdb (gcc 13.3, x86-64, `-O1 -g`):

```text
Thread 2 "hubsim" received signal SIGSEGV, Segmentation fault.
0x0000555555555bfb in frame_decode (raw=0x7ffff00317c0 "\003\002\360", raw_len=61910, ...) at src/frame.c:125
125	    uint8_t rest[rest_len];
=> 0x555555555bfb <frame_decode+265>:	orq    $0x0,-0x8(%rsp,%rax,1)
$1 = (void *) 0x7ffff7f9acd0                         (p $sp)
$3 = 61442                                           (p rest_len)

      0x7ffff7f9a000     0x7ffff7f9b000     0x1000        0x0  ---p
      0x7ffff7f9b000     0x7ffff7fab000    0x10000        0x0  rw-p
```

The crashing line is a declaration. The instruction is a stack probe: with stack-clash
protection (enabled by default on this Ubuntu toolchain) gcc touches a large allocation page by
page, so the first touch below the stack lands in the `---p` guard page. `$sp` is inside it.

`-fstack-usage` and two warnings the Makefile does not enable:

```text
src/frame.c:101:16:frame_decode	160	dynamic
src/frame.c:125:5: warning: ISO C90 forbids variable length array 'rest' [-Wvla]
src/frame.c:101:16: warning: stack usage might be unbounded [-Wstack-usage=]
```

`make SAN=1 run` reports `AddressSanitizer: stack-overflow ... in frame_decode`, called from
`end_of_frame` (src/conn.c:115).

## Root cause

`rest` is a variable-length array whose size is `len + 2`, and `len` is the 16-bit length field
of the received frame. A VLA is carved out of the current thread's stack at run time, with no
failure indication. Up to 65537 bytes are requested from a 65536-byte stack that also holds the
caller's frames. Two consequences:

* a legal frame longer than roughly 58 KB crashes the hub (the report);
* a frame of ten bytes whose length field *claims* 64000 crashes it too, because the array is
  declared before the length is compared with the bytes received. That is a remote crash for
  anyone who can open a connection.

The defect became visible only when sensors with firmware 3.4 had a backlog large enough to fill
a big chunk.

## The fix

Unstuff in place (`solution/src/frame.c`): each output byte is produced from one or two input
bytes, so the write index never passes the read index. The connection's receive buffer already
holds the largest frame. Then validate the length field against the number of bytes that
actually arrived before using it. `frame_decode`'s frame becomes 64 bytes, `static`, and every
test peaks at 6312 bytes.

## Alternative fixes

* A decode buffer in `conn_t`, allocated on the heap, keeping `raw` const. Simple; doubles the
  per-connection memory.
* Stream decoding: unstuff as bytes arrive and keep a running CRC. The best option on a small
  target, and a larger change.
* `malloc(rest_len)` in `frame_decode`: correct if the length is checked first and failure is
  handled.
* Not fixes: a bigger worker stack (memory budget times several hundred), or capping the payload
  at a smaller number (breaks sensors already in the field).

## Prevention

* Build with `-Wvla` (or `-Werror=vla`) and `-Wstack-usage=N` with N derived from the smallest
  thread stack. Both flag this line.
* Review question: "which values in this function come from the wire, and is each one validated
  before it sizes anything?"
* Test the maximum legal message on the real thread stack size, and a short message with a
  maximal length field.
