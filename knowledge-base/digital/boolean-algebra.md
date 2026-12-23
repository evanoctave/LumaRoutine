---
id: kb-boolean-algebra
title: "Boolean algebra"
type: note
domain: digital
tags: [digital, logic]
difficulty: 1
status: draft
prerequisites: []
next: [kb-logic-gates]
verified: false
updated: 2026-12-23
aliases: [De Morgan, Karnaugh map, K-map]
sources: [tb-5-07-digital-logic]
---

# Boolean algebra

Boolean algebra is arithmetic on the values 0 and 1 with three operators: AND ($ab$), OR ($a+b$) and NOT ($\overline{a}$). It is how you simplify a condition, whether the condition will become gates or an `if` statement.

## Identities

| Law | AND form | OR form |
|---|---|---|
| Identity | $a \cdot 1 = a$ | $a + 0 = a$ |
| Null | $a \cdot 0 = 0$ | $a + 1 = 1$ |
| Complement | $a\overline{a} = 0$ | $a + \overline{a} = 1$ |
| Absorption | $a(a+b) = a$ | $a + ab = a$ |
| Distributive | $a(b+c) = ab+ac$ | $a+bc = (a+b)(a+c)$ |
| De Morgan | $\overline{ab} = \overline{a}+\overline{b}$ | $\overline{a+b} = \overline{a}\,\overline{b}$ |

Also useful: $a + \overline{a}b = a + b$, and consensus $ab + \overline{a}c + bc = ab + \overline{a}c$.

## Canonical forms and Karnaugh maps

Sum of products (SOP): OR together one AND term per truth-table row whose output is 1. A Karnaugh map (K-map) lays the rows out in Gray-code order so that neighbors differ in one variable; circle groups of 1, 2, 4 or 8 adjacent ones (edges wrap) to drop variables.

```text
f(a,b,c)      bc=00  01  11  10
        a=0      0    1   1   0
        a=1      0    1   1   1
f = c + a·b
```

## Pitfalls

- In C, `&&`, `||`, `!` are logical and short-circuit; `&`, `|`, `~` are bitwise. `!x` and `~x` differ: `~1` is nonzero.
- De Morgan errors in conditions: `!(a && b)` is `!a || !b`, not `!a && !b`.
- Writing K-map columns as 00, 01, 10, 11. The order must be 00, 01, 11, 10.
- Using a minimal expression where hazards matter: removing the consensus term can leave a glitch in [[combinational-logic]].
- Hand-minimizing register-transfer-level code. The synthesis tool already does it; write what is readable.

## Related

[[logic-gates]] · [[combinational-logic]] · [[bitwise-operations]] · [[number-bases-and-conversions]] · [[glossary-digital-logic]]
