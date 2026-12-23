---
id: kb-extern-and-linkage
title: "extern and linkage"
type: note
domain: c
tags: [linkage, linker, headers]
difficulty: 2
status: draft
prerequisites: [kb-static-keyword]
next: [kb-inline-functions-c]
verified: false
updated: 2026-12-23
aliases: [extern, linkage, one definition]
sources: [tb-1-08-preprocessor-linkage-and-qualifiers]
---

# extern and linkage

Linkage decides whether the same identifier in different places refers to the same object or function. A **declaration** announces a name and type; a **definition** also creates the thing. `extern` declares a name defined elsewhere.

| Linkage | Visible to | Examples |
|---|---|---|
| External | every translation unit in the program | non-`static` functions and file-scope variables |
| Internal | one translation unit | file-scope `static` |
| None | its own block | locals, parameters |

Rule: declare in one header, define in exactly one `.c` file, and include that header in the defining file so the compiler checks that the two agree.

```c
/* counter.h */
extern int counter;          /* declaration: no storage */
void counter_bump(void);     /* functions are extern by default */

/* counter.c would include counter.h and then define: */
int counter = 0;             /* definition */

void counter_bump(void)
{
    ++counter;
}
```

A file-scope `int x;` with no initialiser and no `extern` is a *tentative definition*: it becomes `int x = 0;` at the end of the translation unit. Two such files linking into one program is an error with GCC 10 and later, which default to `-fno-common`.

C++ code calling C functions needs `extern "C"` to suppress name mangling:

```c
#ifdef __cplusplus
extern "C" {
#endif

void counter_reset(void);

#ifdef __cplusplus
}
#endif
```

## Pitfalls

- Defining a variable in a header: `multiple definition` at link time once two files include it.
- Writing `extern int x = 1;` in a header. The initialiser makes it a definition.
- A hand-written `extern` in a `.c` file with a different type from the definition. The linker does not check types; the program misbehaves silently.
- `undefined reference` usually means the defining object file or library is missing from the link command, is listed before the object that needs it (static libraries), was declared `static`, or was compiled as C++ without `extern "C"`.
- Two libraries exporting the same generic name (`init`, `crc`). Prefix external names with the module name.

## Related

- [[static-keyword]] — internal linkage
- [[object-files-and-elf]] — symbols the linker resolves
- [[static-vs-dynamic-linking]] — library link order and resolution
- [[symbol-visibility]] — hiding symbols in shared libraries
- [[name-mangling-and-extern-c]] — the C++ boundary
- [[procedure-debug-linker-errors]] — step-by-step diagnosis
