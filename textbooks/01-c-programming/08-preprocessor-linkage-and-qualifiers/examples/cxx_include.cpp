// Proves the C header is usable from C++ and that the names get C linkage.
#include "devchan.h"

int main()
{
    return devchan_status_str(DEVCHAN_OK)[0] == 'o' ? 0 : 1;
}
