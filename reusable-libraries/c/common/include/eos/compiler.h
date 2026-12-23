/**
 * @file compiler.h
 * @brief Small, portable helper macros used across the eos libraries.
 *
 * Everything here is standard C11 except where a macro is documented as a GCC/Clang attribute
 * with a harmless fallback. Header-only.
 */
#ifndef EOS_COMPILER_H
#define EOS_COMPILER_H

#include <stddef.h>

/** Number of elements of an array object (not a pointer - passing a pointer is a silent bug). */
#define EOS_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

/** Minimum / maximum. Arguments are evaluated twice: no side effects in the arguments. */
#define EOS_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define EOS_MAX(a, b) (((a) > (b)) ? (a) : (b))

/** Explicitly discard a value (an unused parameter or an intentionally ignored result). */
#define EOS_UNUSED(x) ((void)(x))

/** True when x is a power of two. x must be an unsigned expression without side effects. */
#define EOS_IS_POW2(x) (((x) != 0u) && (((x) & ((x) - 1u)) == 0u))

/** Round x up to a multiple of align, where align is a power of two. Unsigned operands. */
#define EOS_ALIGN_UP(x, align) (((x) + ((align) - 1u)) & ~((align) - 1u))

/**
 * Recover a pointer to the enclosing struct from a pointer to one of its members
 * (the intrusive-container idiom). `ptr` must really point at `member` of a `type`.
 */
#define EOS_CONTAINER_OF(ptr, type, member) \
    ((type *)(void *)((char *)(ptr) - offsetof(type, member)))

/** Compile-time assertion usable at file or block scope. */
#define EOS_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)

/* Attributes: real on GCC/Clang, empty elsewhere. */
#if defined(__GNUC__) || defined(__clang__)
#define EOS_NODISCARD __attribute__((warn_unused_result))
#define EOS_PRINTF_LIKE(fmt_idx, first_arg) __attribute__((format(printf, fmt_idx, first_arg)))
#define EOS_WEAK __attribute__((weak))
#else
#define EOS_NODISCARD
#define EOS_PRINTF_LIKE(fmt_idx, first_arg)
#define EOS_WEAK
#endif

#endif /* EOS_COMPILER_H */
