---
id: kb-object-lifetime-cpp
title: "Object lifetime in C++"
type: note
domain: cpp
tags: [cpp, lifetime, dangling, undefined-behavior]
difficulty: 3
status: draft
prerequisites: [kb-raii]
next: [kb-std-span-and-string-view]
verified: false
updated: 2026-12-23
aliases: [lifetime, dangling reference, placement new]
sources: [tb-2-02-raii-and-resource-management, tb-2-01-cpp-core-language]
---

# Object lifetime in C++

An object's **lifetime** starts when storage of the right size and alignment has been obtained and initialization is complete, and ends when its destructor call starts (class types), it is destroyed, or its storage is released or reused. Accessing an object outside its lifetime is undefined behavior, even if the bytes still look right.

| Storage duration | Lives until |
|---|---|
| automatic (local) | end of the block; destroyed in reverse order of construction |
| static | program exit |
| thread | thread exit |
| dynamic | `delete`, or the owning smart pointer is destroyed |
| temporary | end of the full-expression, unless bound to a local reference, which extends it |

```cpp
#include <new>
#include <string>

std::string make();

void demo() {
    const std::string& a = make();        // lifetime extended to end of demo
    // const char* p = make().c_str();    // dangles at the semicolon

    alignas(std::string) unsigned char buf[sizeof(std::string)];
    std::string* s = ::new (static_cast<void*>(buf)) std::string("hi");  // placement new
    s->~basic_string();                   // you must end it yourself
    (void)a;
}
```

Common ways to dangle: returning a reference or pointer to a local; holding a `string_view`, `span`, iterator or element pointer across a `vector` reallocation; a lambda or thread that captured locals by reference.

C++20 lets some operations (`std::malloc`, `std::memcpy`) implicitly create objects of implicit-lifetime types such as plain structs of scalars. It does not license reading an arbitrary byte buffer through a cast pointer.

## Pitfalls

- Lifetime extension does not pass through a function: `const T& r = identity(T{});` dangles.
- Range-for over a member of a temporary (`for (auto x : get().items())`) dangles before C++23.
- A member reference initialized from a constructor argument does not extend anything.
- Members are constructed in **declaration** order, not initializer-list order.
- `reinterpret_cast<Msg*>(rxbuf)` risks alignment and aliasing violations. Use `std::memcpy` into a real object.

## Related

- [[raii]]
- [[smart-pointers]]
- [[std-span-and-string-view]]
- [[storage-duration]]
- [[strict-aliasing]]
- [[undefined-behavior]]
- [[address-sanitizer-output]]
