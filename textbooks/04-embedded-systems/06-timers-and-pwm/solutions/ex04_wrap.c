/* Exercise 4: the program from the statement, unchanged in behaviour.
 * GCC and Clang accept it under -Wall -Wextra: none of the wrong comparisons is diagnosed. */
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    const uint32_t start = 0xFFFFFF00u, timeout = 0x200u;
    const uint32_t nows[] = { 0xFFFFFF80u, 0x00000050u, 0x00000100u };
    for (int i = 0; i < 3; i++) {
        printf("%d %d\n", nows[i] >= start + timeout, nows[i] - start >= timeout);
    }
    const uint16_t s16 = 65530u, n16 = 5u;
    printf("%d %d\n", n16 - s16 >= 10, (uint16_t)(n16 - s16) >= 10);
    return 0;
}
