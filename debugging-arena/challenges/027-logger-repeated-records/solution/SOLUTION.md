# Solution: The log with records nobody sampled

Output captured with gcc 13.3.0 and gdb on Linux x86-64 (4 CPUs).

## 1. Investigation

`make run` shows seq 0 blocks (slots that were never filled), repeats (slots read again) and a
depth just below 2^64. All three follow from one event: a block was taken from an empty queue,
so `count--` wrapped around. Stop there:

```console
$ gdb -batch -ex 'break blockq.c:70 if q->count == 0' -ex run -ex 'print q->count' \
      -ex 'print q->closed' -ex bt -ex next -ex next -ex next -ex 'print q->count' build/dlog
Thread 3 "dlog" hit Breakpoint 1, bq_pop (...) at src/blockq.c:70
70          *out = q->slot[q->tail];
$1 = 0
$2 = false
#0  bq_pop (...) at src/blockq.c:70
#1  0x0000555555555701 in writer_main (arg=0x555555558060 <lp>) at src/logpipe.c:10
...
72          q->count--;
$5 = 18446744073709551615
```

The thread is past the emptiness test with `count == 0` and `closed == false`. The only way there
is through `pthread_cond_wait`: it returned, and the code assumed that meant "there is data".

## 2. Root cause

```c
if (q->count == 0u && !q->closed) {
    pthread_cond_wait(&q->not_empty, &q->lock);
```

`bq_push` broadcasts, so all four idle writers wake for one block. They leave `pthread_cond_wait`
one at a time, each holding the mutex. The first takes the block. The other three do not look
again and take blocks that are not there.

POSIX says a return from `pthread_cond_wait` guarantees only that the mutex is held again.
It may be a spurious wakeup, one broadcast may release many waiters, and even after
`pthread_cond_signal` another thread can take the mutex first and consume the item. The
condition must be re-tested in a loop. Nothing here is a data race: every access is locked, which
is why ThreadSanitizer is not the tool. The error is that knowledge gained under the lock was
assumed to survive releasing it inside the wait.

The two changes in the release interacted: the statistics code was written around a single
wait (`if`, not `while`), and the broadcast made the flaw certain instead of rare.

## 3. The fix

```c
while (q->count == 0u && !q->closed) {
```

The timing code can stay inside the loop; each sleep is added to `idle_us`.

Verification: the broken tree failed `make test` 20 of 20 times, the fixed tree passed 20 of 20.
Changing only `broadcast` back to `signal` (keeping `if`) also failed 20 of 20, in the steady
stream case: a writer that finishes a block and calls `bq_pop` again can take the new block
before the signalled writer gets the mutex.

## 4. Alternatives

* `pthread_cond_signal` plus `while` is correct and wakes fewer threads. Broadcast is then only
  needed in `bq_close`, which already does it. With `while`, this is a performance choice and
  no longer a correctness one.
* A semaphore that counts blocks removes the predicate, but shutdown then needs one post per
  writer (and unnamed semaphores are not available on macOS).

## Prevention

* **Coding rule:** `pthread_cond_wait` appears only as the body of `while (!predicate)`. No
  exceptions, including for "there is only one consumer".
* **Review question:** "If this wait returned for no reason at all, what would happen?"
* **Test:** several consumers, all idle, one item. Assert exactly one delivery.
* **Static check:** clang-tidy `bugprone-spuriously-wake-up-functions` flags a condition wait
  that is not in a loop (not run here).
* **Assert the invariant:** `assert(q->count > 0)` before taking a block turns silent
  corruption into a stack trace at the point of failure.
