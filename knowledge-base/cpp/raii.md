---
id: kb-raii
title: "RAII: resource acquisition is initialization"
type: note
domain: cpp
tags: [cpp, raii, resources]
difficulty: 2
status: draft
prerequisites: []
next: [kb-rule-of-zero-three-five]
verified: false
updated: 2026-12-23
aliases: [RAII, scope guard]
sources: [tb-2-02-raii-and-resource-management]
---

# RAII: resource acquisition is initialization

RAII (Resource Acquisition Is Initialization) means tying a resource (memory, file, lock, peripheral claim, disabled interrupts) to the lifetime of an object: the constructor acquires it, the destructor releases it. Because destructors of automatic objects run on every exit from a scope (fall-through, `return`, `break`, exception), release cannot be forgotten on any path. Members and locals are destroyed in reverse order of construction.

```cpp
#include <cstdio>

class File {
public:
    explicit File(const char* path) : f_(std::fopen(path, "rb")) {}
    ~File() { if (f_) std::fclose(f_); }
    File(const File&) = delete;             // two owners would close twice
    File& operator=(const File&) = delete;
    std::FILE* get() const { return f_; }
    explicit operator bool() const { return f_ != nullptr; }
private:
    std::FILE* f_;
};

int first_byte(const char* path) {
    File f(path);
    if (!f) return -1;
    return std::fgetc(f.get());             // closed after fgetc, on this path too
}
```

Standard RAII types: `std::unique_ptr`, `std::vector`, `std::string`, `std::fstream`, `std::lock_guard`, `std::scoped_lock`, `std::jthread` (requests stop and joins).

In firmware the same shape guards a critical section: save the interrupt mask and disable in the constructor, restore the saved value in the destructor.

## Pitfalls

- Writing `std::lock_guard<std::mutex>{m};` with no variable name. It is a temporary that unlocks at the end of that statement.
- A constructor that throws: the destructor of that object does **not** run. Already constructed members are destroyed, so hold each raw resource in its own member wrapper.
- Unwinding is not guaranteed for an uncaught exception, and `std::exit`, `abort`, `longjmp` over the object, or a reset skip or break destructors. `longjmp` past an object with a non-trivial destructor is undefined behavior.
- Destructors are `noexcept` by default; an exception escaping one calls `std::terminate`. Report close or flush failures through an explicit `close()` member.
- Releasing in the destructor but leaving copy operations compiler-generated, which double-releases.

## Related

- [[rule-of-zero-three-five]]
- [[smart-pointers]]
- [[object-lifetime-cpp]]
- [[exceptions-vs-error-codes]]
- [[critical-sections]]
- [[snippet-scope-guard-cpp]]
