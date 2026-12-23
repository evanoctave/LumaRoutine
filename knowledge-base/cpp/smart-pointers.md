---
id: kb-smart-pointers
title: "Smart pointers: unique_ptr, shared_ptr, weak_ptr"
type: note
domain: cpp
tags: [cpp, memory, ownership]
difficulty: 2
status: draft
prerequisites: [kb-raii]
next: [kb-object-lifetime-cpp]
verified: false
updated: 2026-12-23
aliases: [unique_ptr, shared_ptr, weak_ptr]
sources: [tb-2-02-raii-and-resource-management]
---

# Smart pointers: unique_ptr, shared_ptr, weak_ptr

A smart pointer is an object that owns a dynamically allocated resource and releases it in its destructor. The type states the ownership model.

| Type | Ownership | Cost | Use |
|---|---|---|---|
| `std::unique_ptr<T>` | one owner, movable only | pointer-sized with the default deleter on common implementations | default choice |
| `std::shared_ptr<T>` | reference counted | two pointers plus a control block, atomic counts | genuinely shared lifetime |
| `std::weak_ptr<T>` | observes a `shared_ptr` | keeps the control block alive | caches, breaking cycles |
| `T*` / `T&` | none | none | borrow that does not outlive the owner |

```cpp
#include <cstdio>
#include <memory>

struct FileCloser {
    void operator()(std::FILE* f) const { std::fclose(f); }
};
using FilePtr = std::unique_ptr<std::FILE, FileCloser>;   // wraps a C API

FilePtr open_read(const char* p) { return FilePtr(std::fopen(p, "rb")); }

struct Node {
    std::shared_ptr<Node> next;   // owning edge
    std::weak_ptr<Node> prev;     // non-owning back edge: no cycle
};

int demo() {
    auto a = std::make_shared<Node>();
    a->next = std::make_shared<Node>();
    a->next->prev = a;
    if (auto p = a->next->prev.lock()) {   // empty if already destroyed
        return static_cast<int>(p.use_count());
    }
    return 0;
}
```

## Pitfalls

- Building two `shared_ptr`s from one raw pointer: two control blocks, double delete. Use `std::enable_shared_from_this` to get one from inside the object.
- Cycles of `shared_ptr` never free.
- Thread safety covers the reference count only. The pointee, and one `shared_ptr` object written by several threads, still need synchronization (or `std::atomic<std::shared_ptr<T>>`, C++20).
- `make_shared` puts object and control block in one allocation, so a surviving `weak_ptr` keeps the object's storage from being freed.
- Storing `get()` somewhere that outlives the owner, or calling `delete` on it.
- On small firmware targets both `make_unique` and `make_shared` use the heap; see whether your project allows it.

## Related

- [[raii]]
- [[move-semantics]]
- [[object-lifetime-cpp]]
- [[pimpl-idiom]]
- [[memory-pools]]
- [[address-sanitizer-output]]
