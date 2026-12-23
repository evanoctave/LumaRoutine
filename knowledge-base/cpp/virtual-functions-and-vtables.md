---
id: kb-virtual-functions-and-vtables
title: "Virtual functions and vtables"
type: note
domain: cpp
tags: [cpp, polymorphism, vtable]
difficulty: 2
status: draft
prerequisites: []
next: [kb-cpp-in-embedded]
verified: false
updated: 2026-12-23
aliases: [virtual, vtable, vptr, dynamic dispatch, object slicing]
sources: [tb-2-01-cpp-core-language, tb-2-08-cpp-for-embedded-systems]
---

# Virtual functions and vtables

A virtual function is dispatched on the dynamic type of the object, so a call through `Base&` or `Base*` runs the derived override. Typical implementations (the C++ standard does not prescribe one) give each polymorphic class a table of function pointers, the **vtable**, and each object a hidden pointer to it, the **vptr**.

```
object            vtable for Temp (read-only data)
+--------+        +-----------------+
| vptr   |------> | &Temp::read     |
| fields |        | &Temp::~Temp .. |
+--------+        +-----------------+
call: load vptr -> load slot -> indirect branch
```

Cost: one pointer per object, one table per class, two loads and an indirect call that usually cannot be inlined.

```cpp
struct Sensor {
    virtual ~Sensor() = default;       // needed to delete via Sensor*
    virtual int read() = 0;            // pure virtual: Sensor is abstract
};

struct Temp final : Sensor {
    int read() override { return 25; } // override: compile error if no match
};

int poll(Sensor& s) { return s.read(); }

int demo() { Temp t; return poll(t); }
```

`final` lets the compiler devirtualize calls made through that type.

## Pitfalls

- Deleting a derived object through a base pointer whose destructor is not virtual: undefined behavior.
- **Slicing:** passing or copying a `Derived` as a `Base` value keeps only the base part.
- Calling a virtual function in a constructor or destructor dispatches to the class being constructed or destroyed, not to a further derived one. Calling a pure virtual that way is undefined.
- A signature that differs by `const` or a parameter type hides instead of overriding; always write `override`.
- Default arguments come from the static type, the body from the dynamic type.
- `undefined reference to 'vtable for X'` usually means the first non-inline virtual function of `X` was declared and never defined.

## Related

- [[concepts-cpp20]]
- [[crtp]]
- [[type-erasure]]
- [[function-pointers]]
- [[hardware-abstraction-pattern]]
- [[pipelining]]
