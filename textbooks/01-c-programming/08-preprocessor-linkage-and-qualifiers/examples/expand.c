/* Input for `make pp`: no #include, so the preprocessor output stays short. */
#define TICK_HZ 1000u
#define MS_TO_TICKS(ms) ((ms) * TICK_HZ / 1000u)
#define STR_RAW(x) #x
#define STR(x) STR_RAW(x)
#define SWAP_INT(a, b)  \
    do {                \
        int tmp_ = (a); \
        (a) = (b);      \
        (b) = tmp_;     \
    } while (0)

unsigned delay = MS_TO_TICKS(5 + 5);
const char *rate = STR(TICK_HZ);
const char *name = STR_RAW(TICK_HZ);

void order(int *lo, int *hi)
{
    if (*lo > *hi)
        SWAP_INT(*lo, *hi);
}
