# Solution — dbg-016 The session summary where every run ends when it starts

Everything below was run on Linux x86-64 with gcc 13.3, clang 18.1 and gdb 15.1.

## 1. Read the symptom

```console
$ make run
session          start     end       span       samples       min       max      mean
warmup           08:02:11  08:02:11  000:09:50       60     21.40     38.39     33.03
```

* `span` is `last_s - first_s` and it is correct (9 min 50 s), so `first_s != last_s`. The
  parser and the statistics are not the problem.
* Only the two columns produced by the **same function** are wrong, and they are wrong in the
  same way: equal to each other.
* The colleague's observation is the best clue in the ticket: with clang the *other* value
  wins.

```console
$ make clean && make CC=clang run
warmup           08:12:01  08:12:01  000:09:50       60     21.40     38.39     33.03
```

Something whose result depends on the compiler, in a line with two calls to one function, smells
like *order of evaluation*.

## 2. Look at what the function returns

```console
$ gdb -q build/dlreport
(gdb) break tf_clock
Breakpoint 1 at 0x12b8: file src/timefmt.c, line 10.
(gdb) run data/bench_0412.log
Breakpoint 1, tf_clock (epoch_s=1775981521) at src/timefmt.c:10
(gdb) bt 3
#0  tf_clock (epoch_s=1775981521) at src/timefmt.c:10
#1  0x0000555555555eb9 in report_session_line (s=0x555555559080 <log>, out=0x7fffffffb4c0 "session          start     end       span       samples       min       max      mean", cap=128) at src/report.c:34
#2  0x0000555555556003 in report_write (log=0x555555559080 <log>, fp=0x7ffff7e045c0 <_IO_2_1_stdout_>) at src/report.c:50
(gdb) finish
Value returned is $1 = 0x555555559050 <text> "08:12:01"
(gdb) continue
Breakpoint 1, tf_clock (epoch_s=1775980931) at src/timefmt.c:10
(gdb) finish
Value returned is $2 = 0x555555559050 <text> "08:02:11"
(gdb) info symbol $
text in section .bss of .../build/dlreport
```

Three facts in that transcript:

1. The first call that actually runs is the one for `last_s` (`epoch_s=1775981521`, 08:12:01).
   gcc on x86-64 evaluated the arguments right to left.
2. Both calls return the **same address**, `0x555555559050`.
3. That address is the symbol `text` in `.bss`: an object with static storage duration.

When `snprintf` finally runs it receives `0x555555559050` twice. Whatever the last call wrote
there is printed twice. With gcc the last call was `tf_clock(s->first_s)`, so both columns
show the start; clang evaluates left to right, so its last call was `tf_clock(s->last_s)` and
both columns show the end.

Why does `span` survive? `tf_span()` has its *own* static array, and it is called only once
per line.

`make SAN=1 test` reports nothing: no memory is accessed out of bounds or after its lifetime.
The buffer exists for the whole run of the program. Sanitizers find invalid accesses, not
valid accesses to the wrong data. That is worth remembering: this class of defect is found by
reading values, not by a tool that shouts.

## 3. Root cause

```c
const char *tf_clock(uint32_t epoch_s)
{
    static char text[TF_CLOCK_LEN];
    ...
    return text;
}
```

The language rules involved:

* **Storage duration (C11 6.2.4).** A block-scope object declared `static` exists once for the
  whole execution of the program. Every call of `tf_clock()` uses the same nine bytes. The
  pointer the function returns never becomes invalid — but the *value* it pointed to when it
  was returned is destroyed by the next call. It is a pointer that outlives the data the caller
  wanted, even though it does not outlive the object.
* **Order of evaluation (C11 6.5.2.2 paragraph 10).** The order in which the arguments of a
  call are evaluated is unspecified; the only guarantee is that all of them are complete before
  the called function starts. A compiler may choose any order, a different one in every call.
  Code whose result depends on it is wrong on every compiler, even when the output happens to
  look right.

The function worked for years because every caller used it at most once per statement. The
2.3 change was the first to call it twice before using the first result. Nothing in the
header warned about that: the contract ("valid only until the next call") was not written down.
The same design exists in the C library — `asctime()`, `ctime()`, `strtok()`, `strerror()`,
`inet_ntoa()`, `getenv()` on some systems — and it causes the same bug there.

## 4. The fix

The caller owns the characters (`solution/include/timefmt.h`, `solution/src/timefmt.c`):

```c
const char *tf_clock(uint32_t epoch_s, char out[TF_CLOCK_LEN]);
const char *tf_span(uint32_t seconds, char out[TF_SPAN_LEN]);
```

and in `report_session_line()` (`solution/src/report.c`):

```c
char start[TF_CLOCK_LEN], end[TF_CLOCK_LEN], span[TF_SPAN_LEN];
...
s->name, tf_clock(s->first_s, start), tf_clock(s->last_s, end),
tf_span(s->last_s - s->first_s, span),
```

Why it is correct: each result now lives in a distinct array with automatic storage duration
that exists until `report_session_line()` returns, i.e. past the `snprintf` that reads it.
Evaluation order no longer matters because the calls do not share state. As a bonus the
functions are now re-entrant and thread-safe.

```console
$ make test
ok   parsing_and_stats
ok   single_line
ok   midnight_and_negative
ok   one_sample_session
ok   limits
ok   whole_report
45 checks, 0 failed
$ make run
warmup           08:02:11  08:12:01  000:09:50       60     21.40     38.39     33.03
```

Task 3 (can it bite elsewhere?): `tf_span()` had exactly the same shape and would have failed
the day somebody printed two spans in one line, so it was changed as well. `fmt_temp()` in
`report.c` was already written with a caller-supplied buffer — which is why `min`, `max` and
`mean` were never affected although they are three calls in one statement.

## 5. Alternative fixes

| Fix | Verdict |
|---|---|
| Copy the first result into a local array before the second call (`strcpy(start, tf_clock(...))`) | Works, passes the tests, but leaves the trap in the API for the next caller. |
| Split the `snprintf` into several calls so that each `tf_clock()` result is consumed before the next call | Works; same objection, and it is fragile under later edits. |
| Rotate through a small ring of static buffers (4 results stay valid) | Seen in real code. It only moves the cliff: the fifth use in one expression fails, and it is still not thread-safe. Avoid. |
| Return a small struct by value: `typedef struct { char s[9]; } clock_text_t;` | Correct and convenient (`tf_clock(t).s`); the temporary lives until the end of the full expression. A good choice when the text is short. |
| `malloc` the result | Correct, but now every caller must free; wrong tool for a 9-byte string. |

## Prevention

* **Coding rule:** a function that produces text takes the destination buffer (and its size)
  from the caller, or returns a struct by value. Never return a pointer to a function-local
  `static` buffer from a public API. (Compare `asctime` → `strftime`, `strtok` → `strtok_r`,
  `inet_ntoa` → `inet_ntop`.)
* **Review question:** "Who owns the memory behind this returned pointer, and until when is its
  *content* valid?" If the answer is "until the next call", it must be in the header in
  capital letters — or better, the API must change.
* **Test:** the 2.3 change had no test for the new column. One assertion on a session whose
  start and end differ would have caught it; `tests/test_report.c` now has several.
* **Static analysis:** `clang-tidy` has `concurrency-mt-unsafe` for the libc functions of this
  family; `cppcheck --enable=all` does not flag a home-made one. `grep -n 'static char'
  src/*.c` is a cheap review aid. No compiler warning catches this (`-Wall -Wextra` is silent,
  as you saw).
* **Habit:** when a result differs between two compilers, suspect unspecified or undefined
  behaviour first, and treat it as a gift: it is a reproducible lead.
