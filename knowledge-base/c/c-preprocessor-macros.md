---
id: kb-c-preprocessor-macros
title: "C preprocessor macros"
type: note
domain: c
tags: [preprocessor, macros, headers]
difficulty: 2
status: draft
prerequisites: []
next: [kb-inline-functions-c]
verified: false
updated: 2026-12-23
aliases: [macros, include guard, object-like macro]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers]
---

# C preprocessor macros

The preprocessor rewrites source text before the compiler parses it. A macro is token substitution: it knows nothing of types, scope or evaluation. Use it for what functions cannot do (conditional compilation, include guards, stringifying, `__FILE__` and `__LINE__`); otherwise prefer `enum`, `static const` or `static inline`.

| Construct | Effect |
|---|---|
| `#x` | the argument as a string literal |
| `a##b` | paste two tokens into one |
| `__VA_ARGS__` | the variable arguments of a `...` macro |
| `#ifdef`, `#if defined(X)` | conditional compilation |
| `-DNAME=value` | define from the compiler command line |
| `gcc -E file.c` | show the preprocessed output |

```c
#ifndef LOG_UTIL_H               /* include guard */
#define LOG_UTIL_H
#include <stdio.h>

#define SQUARE(x)  ((x) * (x))   /* parenthesise arguments and result */

#define STR_(x) #x
#define STR(x)  STR_(x)          /* two levels: expand, then stringify */

#define CHECK(cond)                                              \
    do {                                                         \
        if (!(cond)) {                                           \
            fprintf(stderr, "%s:%d: %s\n",                       \
                    __FILE__, __LINE__, #cond);                  \
        }                                                        \
    } while (0)                  /* behaves as one statement */

#define BUF_LEN 64
static const char buf_len_text[] = STR(BUF_LEN);   /* "64" */

static inline void log_len(void)
{
    CHECK(SQUARE(8) == BUF_LEN);
    puts(buf_len_text);
}
#endif
```

## Pitfalls

- `#define DOUBLE(x) x + x`: `DOUBLE(2) * 3` becomes `2 + 2 * 3`.
- Double evaluation: `SQUARE(i++)` modifies `i` twice without sequencing (undefined); `MAX(read_reg(), 5)` may read a register twice.
- A trailing semicolon inside the definition, or a multi-statement body without `do { } while (0)`, breaks `if`/`else`.
- A misspelled name in `#if` silently evaluates to 0. `-Wundef` reports it.
- A space before the parenthesis (`#define F (x)`) makes an object-like macro.
- Macros ignore scope; prefix names to avoid collisions.

## Related

- [[inline-functions-c]] — the typed alternative
- [[compilation-pipeline]] — where preprocessing happens
- [[snippet-static-assert]] — compile-time checks
- [[snippet-container-of]] — a justified macro
- [[sequence-points]] — why double evaluation can be undefined
- [[gcc-warning-flags]] — warnings that catch macro mistakes
