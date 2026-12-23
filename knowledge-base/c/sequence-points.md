---
id: kb-sequence-points
title: "Sequence points and evaluation order"
type: note
domain: c
tags: [c, evaluation-order, undefined-behavior]
difficulty: 3
status: draft
prerequisites: [kb-undefined-behavior]
next: []
verified: false
updated: 2026-12-23
aliases: [sequenced before, evaluation order]
sources: [tb-1-07-undefined-behavior-and-integer-rules]
---

# Sequence points and evaluation order

A sequence point is a place where all side effects of earlier evaluations are complete before later ones start. C11 words this as "sequenced before". Modifying a scalar object twice, or modifying it and reading it for another purpose, with no sequencing between the two is [[undefined-behavior]].

| Sequencing exists | No sequencing |
|---|---|
| end of a full expression (`;`, the controlling expression of `if`, `while`, `for`) | between operands of `+ - * / & \| ^ ==` and most others |
| left operand before right for `&&`, `\|\|`, `,` (comma operator) | between function arguments |
| first operand of `?:` before the chosen branch | between the two sides of `=` (apart from using the right value to store) |
| after all arguments are evaluated, before the call | between elements of an initializer list (order unspecified) |

Undefined:

```
i = i++;
a[i] = i++;
printf("%d %d\n", i++, i++);
```

Defined but order **unspecified**: `x = f() + g();` calls both, in either order.

Fix by splitting into statements:

```c
#include <assert.h>

static int counter;
static int next(void) { return ++counter; }

int main(void)
{
    int first = next();      /* order is now fixed */
    int second = next();
    assert(second - first == 1);

    int i = 0, a[2] = {0, 0};
    a[i] = i + 10;
    i++;
    assert(a[0] == 10 && i == 1);
    return 0;
}
```

The comma that separates function arguments is not the comma operator.

## Pitfalls

- `buf[head] = read_byte(head++);` and similar one-liners in drivers.
- Two `volatile` register reads in one expression, such as `REG_A - REG_B`: the order of the reads is unspecified, which matters for registers with read side effects. Read into locals one at a time ([[volatile-keyword]]).
- `value = (read_u8() << 8) | read_u8();` may read the low byte first.
- Assuming operator precedence sets evaluation order. It only sets grouping.
- Relying on sequencing for another thread or an interrupt. Sequence points order one thread of execution only; cross-context ordering needs atomics or barriers.

## Related

- [[undefined-behavior]]
- [[implementation-defined-behavior]]
- [[volatile-keyword]]
- [[sheet-c-operator-precedence]]
- [[atomic-operations-and-barriers]]
