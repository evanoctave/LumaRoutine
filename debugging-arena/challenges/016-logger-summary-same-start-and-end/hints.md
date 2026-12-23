# Hints — dbg-016

Open one hint at a time. Try for ten minutes after each before opening the next.

## Hint 1

The span column is computed from the same two numbers and it is right, so `s->first_s` and
`s->last_s` are different when `report_session_line()` runs. The numbers are fine; the *text*
is not. Stop reading `report.c` and look at what the formatter hands back. In gdb:
`break tf_clock`, `run data/bench_0412.log`, then `finish` — gdb prints "Value returned".
Do it for two consecutive calls and compare everything gdb shows you, not only the string.

## Hint 2

`finish` shows a pointer *and* the text behind it. The texts of the two calls differ. The
pointers do not. `snprintf` receives its arguments only after **all** of them have been
evaluated — so what does it find behind two equal pointers at that moment? Ask gdb where that
address lives: `info symbol <address>`.

## Hint 3

The storage that `tf_clock()` returns a pointer to has static storage duration: there is exactly
one of it in the whole program, and every call overwrites it. The pointer from the first call
is still "valid" in the sense that the memory exists, but the text it pointed to is gone as
soon as the second call runs. Which of the two calls runs last is not specified by C (argument
evaluation order), which is why gcc and clang show different winners. The repair belongs in
the interface of `tf_clock()` — who should own the characters? — and `tf_span()` has the same
shape.
