/**
 * @file topic.c
 * @brief Topic validation and matching (see topic.h).
 */
#include "topic.h"

#include <stddef.h>
#include <string.h>

bool topic_name_valid(const char *topic)
{
    if (topic == NULL) {
        return false;
    }
    size_t len = strlen(topic);
    return len != 0 && len <= TOPIC_MAX_LEN && strpbrk(topic, "+#") == NULL;
}

bool topic_filter_valid(const char *filter)
{
    if (filter == NULL || filter[0] == '\0' || strlen(filter) > TOPIC_MAX_LEN) {
        return false;
    }
    for (const char *p = filter; *p != '\0'; p++) {
        bool starts_level = p == filter || p[-1] == '/';
        if (*p == '+' && (!starts_level || (p[1] != '/' && p[1] != '\0'))) {
            return false;
        }
        if (*p == '#' && (!starts_level || p[1] != '\0')) {
            return false;
        }
    }
    return true;
}

bool topic_matches(const char *filter, const char *topic)
{
    while (*filter != '\0') {
        if (*filter == '#') {
            return true;
        }
        if (*filter == '+') {
            while (*topic != '\0' && *topic != '/') {
                topic++;
            }
            filter++;
        } else if (*filter == *topic) {
            filter++;
            topic++;
        } else {
            /* "a/#" also covers "a" itself */
            return *topic == '\0' && strcmp(filter, "/#") == 0;
        }
    }
    return *topic == '\0';
}
