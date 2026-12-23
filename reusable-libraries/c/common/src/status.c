#include "eos/status.h"

const char *eos_status_str(eos_status_t st)
{
    switch (st) {
#define EOS_STATUS_STR(name, value, text) case name: return text;
        EOS_STATUS_TABLE(EOS_STATUS_STR)
#undef EOS_STATUS_STR
    }
    /* Not in a default: label on purpose - adding a code without updating the table is then a
     * -Wswitch warning instead of a silent "unknown". */
    return "unknown status";
}

const char *eos_status_name(eos_status_t st)
{
    switch (st) {
#define EOS_STATUS_NAME(name, value, text) case name: return #name;
        EOS_STATUS_TABLE(EOS_STATUS_NAME)
#undef EOS_STATUS_NAME
    }
    return "EOS_?";
}
