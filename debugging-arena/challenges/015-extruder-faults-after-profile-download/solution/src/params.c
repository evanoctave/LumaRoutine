/* params.c - storage of the heating profile. */
#include "params.h"

#define DEFAULT_SETPOINT 600   /* 60.0 degC: warm, harmless */

static int16_t s_profile[PROFILE_POINTS];

void params_init(void)
{
    for (unsigned i = 0; i < PROFILE_POINTS; i++) {
        s_profile[i] = DEFAULT_SETPOINT;
    }
}

param_status_t params_write_block(uint16_t offset, uint8_t count, const int16_t *values)
{
    /* the whole block must fit: written so that no sum of the two can wrap */
    if (count == 0u || count > PROFILE_POINTS || offset > PROFILE_POINTS - count) {
        return PARAM_ERR_RANGE;
    }
    /* validate everything first so that a refused block leaves no partial profile */
    for (unsigned i = 0; i < count; i++) {
        if (values[i] < 0 || values[i] > SETPOINT_MAX) {
            return PARAM_ERR_VALUE;
        }
    }
    for (unsigned i = 0; i < count; i++) {
        s_profile[offset + i] = values[i];
    }
    return PARAM_OK;
}

int16_t params_get(uint16_t index)
{
    if (index >= PROFILE_POINTS) {
        index = PROFILE_POINTS - 1;
    }
    return s_profile[index];
}
