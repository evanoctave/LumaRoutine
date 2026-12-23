/* Layout facts for the 32-bit Arm procedure call standard (AAPCS32), checked at
 * compile time. Nothing here runs: if it compiles, the numbers are right. */
#include <stddef.h>
#include <stdint.h>

struct ptr_mix {
    char tag;
    void *ptr;
    char end;
};

struct dbl_mix {
    char tag;
    double d;
    char end;
};

_Static_assert(sizeof(void *) == 4, "32-bit pointers");
_Static_assert(sizeof(long) == 4, "long is 32 bits");
_Static_assert(sizeof(struct ptr_mix) == 12, "4-byte pointer alignment");
_Static_assert(offsetof(struct ptr_mix, ptr) == 4, "pointer offset");
_Static_assert(_Alignof(double) == 8, "AAPCS32 aligns double to 8");
_Static_assert(_Alignof(uint64_t) == 8, "AAPCS32 aligns uint64_t to 8");
_Static_assert(sizeof(struct dbl_mix) == 24, "double forces 8-byte steps");
