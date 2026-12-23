---
id: kb-function-pointers
title: "Function pointers"
type: note
domain: c
tags: [pointers, callbacks, dispatch]
difficulty: 3
status: draft
prerequisites: [kb-void-pointers]
next: [kb-callback-patterns-in-c]
verified: false
updated: 2026-12-23
aliases: [callbacks, pointer to function]
sources: [tb-1-09-function-pointers-callbacks-state-machines]
---

# Function pointers

A function pointer holds the address of a function with one specific signature, so the code to run can be chosen at run time. It is the C mechanism behind callbacks, driver operation tables, state machines and vector tables.

Declaration syntax: `int (*op)(int, int);` is a pointer to function; `int *op(int, int);` is a function returning `int *`. A `typedef` of the function type keeps this readable. A function name converts to its address, so `op = add;` and `op(2, 3)` need no `&` or `*`.

```c
#include <assert.h>
#include <stddef.h>

typedef int binop_fn(int, int);

static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }

static binop_fn *const ops[] = { add, sub };   /* const table: can live in flash */

static int dispatch(size_t code, int a, int b, int *out)
{
    if (code >= sizeof ops / sizeof ops[0] || ops[code] == NULL) {
        return -1;
    }
    *out = ops[code](a, b);
    return 0;
}

int main(void)
{
    int r = 0;
    assert(dispatch(1, 7, 2, &r) == 0 && r == 5);
    assert(dispatch(9, 7, 2, &r) == -1);
    return 0;
}
```

A reusable callback also takes a context pointer, so one function can serve many instances without global variables:

```c
typedef void event_cb(void *ctx, int event);

struct source {
    event_cb *cb;
    void *ctx;
};

void source_emit(const struct source *s, int event)
{
    if (s->cb) {
        s->cb(s->ctx, event);
    }
}
```

## Pitfalls

- Calling through a pointer whose type does not match the function's definition is undefined behavior. A cast that silences the warning does not fix it.
- Indexing a dispatch table with an unchecked value from outside (a command byte, a state read from memory) jumps to an arbitrary address.
- `void (*f)()` means "unspecified parameters" before C23, which disables argument checking. Write `(void)`.
- Converting between `void *` and a function pointer is not defined by ISO C (POSIX relies on it for `dlsym`). Do not store callbacks in a `void *`.
- Registering a context pointer to a local variable, then receiving the callback after the function has returned.
- A callback run from an interrupt handler is bound by interrupt rules; document the calling context.

## Related

- [[callback-patterns-in-c]] — registration and context conventions
- [[dispatch-tables]] — table-driven command handling
- [[table-driven-state-machines]] — states as function pointers
- [[void-pointers]] — the context argument
- [[isr-design-rules]] — limits on callbacks called from interrupts
- [[snippet-function-pointer-table]] — a ready-made table skeleton
