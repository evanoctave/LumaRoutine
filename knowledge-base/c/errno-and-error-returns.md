---
id: kb-errno-and-error-returns
title: "errno and error returns"
type: note
domain: c
tags: [error-handling, posix, stdlib]
difficulty: 2
status: draft
prerequisites: []
next: [kb-error-handling-patterns]
verified: false
updated: 2026-12-23
aliases: [errno, perror, strerror, error codes]
sources: [tb-1-12-defensive-c-and-coding-standards]
---

# errno and error returns

C has no exceptions: a function reports failure through its return value, and some also store a reason in `errno`, a per-thread integer from `<errno.h>`. Read `errno` **only after the return value says the call failed**; successful calls may leave it non-zero, and no library function sets it to zero.

| Convention | Failure looks like | Where the reason is |
|---|---|---|
| POSIX system calls | `-1` | `errno` |
| Functions returning pointers | `NULL` | often `errno` (POSIX `fopen`, `malloc`) |
| `pthread_*` | the error number itself | return value, not `errno` |
| `strtol` | ambiguous limit value | set `errno = 0` first, then check |
| Your own API | non-zero status enum | the status; keep `errno` out |

```c
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

typedef enum { PARSE_OK, PARSE_EMPTY, PARSE_JUNK, PARSE_RANGE } parse_status;

parse_status parse_int(const char *s, int *out)
{
    char *end;
    errno = 0;                       /* strtol only sets it on error */
    long v = strtol(s, &end, 10);
    if (end == s) {
        return PARSE_EMPTY;
    }
    if (*end != '\0') {
        return PARSE_JUNK;
    }
    if (errno == ERANGE || v < INT_MIN || v > INT_MAX) {
        return PARSE_RANGE;
    }
    *out = (int)v;                   /* written only on success */
    return PARSE_OK;
}
```

`perror("open")` prints your prefix plus the message for the current `errno`.

## Pitfalls

- Testing `errno` instead of the return value.
- Calling something else (a log statement, `close`) before saving it: `int err = errno;`.
- Ignoring return values of `write`, `read`, `close` or `snprintf`. A short count from `read` or `write` is not an error; loop.
- Treating `EINTR` or `EAGAIN` as fatal.
- `strerror` is not guaranteed thread-safe; `strerror_r` has two incompatible variants.
- Returning `-1` for every failure, so the caller cannot distinguish "retry" from "give up".
- On a microcontroller, `errno` support depends on the C library and its thread configuration.

## Related

- [[error-handling-patterns]] — status codes and cleanup paths
- [[system-calls]] — where errno values originate
- [[signals]] — the source of EINTR
- [[error-handling-in-firmware]] — what to do without an operating system
- [[exceptions-vs-error-codes]] — the C++ trade-off
- [[posix-threads]] — functions that return the error
