/* msgdb.c - message database of the drive test bench (from DTB-ICD-004 rev C). */
#include "msgdb.h"

#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

static const signal_def_t motor_status_signals[] = {
    { "speed",   0, 2, true,  1.0,  0.0,   0, "rpm"  },
    { "current", 2, 2, true,  0.01, 0.0,   2, "A"    },
    { "temp",    4, 1, false, 1.0,  -40.0, 0, "degC" },
    { "fault",   5, 1, false, 1.0,  0.0,   0, ""     },
};

static const signal_def_t motor_setpoint_signals[] = {
    { "speed",  0, 2, true,  1.0, 0.0, 0, "rpm" },
    { "enable", 2, 1, false, 1.0, 0.0, 0, ""    },
};

static const signal_def_t battery_signals[] = {
    { "voltage", 0, 2, false, 0.01, 0.0, 2, "V" },
    { "current", 2, 2, true,  0.1,  0.0, 1, "A" },
    { "soc",     4, 1, false, 0.5,  0.0, 1, "%" },
};

static const signal_def_t ambient_signals[] = {
    { "temp",     0, 2, true,  0.1, 0.0, 1, "degC" },
    { "humidity", 2, 1, false, 0.5, 0.0, 1, "%"    },
};

static const msg_def_t messages[] = {
    { 0x100u, "MOTOR_STATUS",   6, motor_status_signals,   COUNT_OF(motor_status_signals)   },
    { 0x120u, "MOTOR_SETPOINT", 3, motor_setpoint_signals, COUNT_OF(motor_setpoint_signals) },
    { 0x180u, "BATTERY",        5, battery_signals,        COUNT_OF(battery_signals)        },
    { 0x2A0u, "AMBIENT",        3, ambient_signals,        COUNT_OF(ambient_signals)        },
};

const msg_def_t *msgdb_find(uint32_t id)
{
    size_t i;

    for (i = 0; i < COUNT_OF(messages); i++) {
        if (messages[i].id == id) {
            return &messages[i];
        }
    }
    return NULL;
}

size_t msgdb_count(void)
{
    return COUNT_OF(messages);
}

const msg_def_t *msgdb_at(size_t index)
{
    return index < COUNT_OF(messages) ? &messages[index] : NULL;
}
