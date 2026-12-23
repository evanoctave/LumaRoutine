---
id: kb-rule-of-zero-three-five
title: "Rule of zero, three and five"
type: note
domain: cpp
tags: [cpp, special-members, ownership]
difficulty: 2
status: draft
prerequisites: [kb-raii]
next: [kb-move-semantics]
verified: false
updated: 2026-12-23
aliases: [rule of five, rule of zero, special member functions]
sources: [tb-2-02-raii-and-resource-management, tb-2-03-move-semantics-and-value-categories]
---

# Rule of zero, three and five

The special member functions that control ownership are the destructor, copy constructor, copy assignment, move constructor and move assignment. **Rule of zero:** write none of them; hold resources in members that already manage themselves. **Rule of three:** if a class needs a custom destructor, copy constructor or copy assignment, it almost certainly needs all three. **Rule of five:** since C++11, also decide on the two move operations.

| You declare | Implicit copy | Implicit move |
|---|---|---|
| nothing | generated | generated |
| destructor | generated (deprecated) | **not declared** |
| copy constructor or copy assignment | the other still generated (deprecated) | **not declared** |
| move constructor or move assignment | **deleted** | the other **not declared** |

"Generated" still means deleted if a member or base cannot be copied or moved. "Not declared" means rvalues silently fall back to the copy operations.

```cpp
#include <algorithm>
#include <cstddef>
#include <utility>

class Buffer {                       // rule of five
public:
    explicit Buffer(std::size_t n) : n_(n), p_(new unsigned char[n]{}) {}
    ~Buffer() { delete[] p_; }
    Buffer(const Buffer& o) : n_(o.n_), p_(new unsigned char[o.n_]) {
        std::copy_n(o.p_, n_, p_);
    }
    Buffer(Buffer&& o) noexcept
        : n_(std::exchange(o.n_, 0)), p_(std::exchange(o.p_, nullptr)) {}
    Buffer& operator=(Buffer o) noexcept {   // by value: serves copy and move
        std::swap(n_, o.n_);
        std::swap(p_, o.p_);
        return *this;
    }
private:
    std::size_t n_;
    unsigned char* p_;
};
```

With `std::vector<unsigned char>` as the only member, all of that disappears: rule of zero.

## Pitfalls

- Adding an empty or logging destructor and unknowingly turning every move into a copy.
- Copy assignment that frees first and then copies, which breaks on self-assignment and on a failed allocation. Copy-and-swap (above) avoids both.
- Move operations without `noexcept`: `std::vector` reallocation then copies instead, when the type is copyable.
- A polymorphic base needs `virtual ~Base() = default;`, which suppresses moves. Default or delete the copy and move members explicitly.

## Related

- [[raii]]
- [[move-semantics]]
- [[smart-pointers]]
- [[virtual-functions-and-vtables]]
- [[pimpl-idiom]]
