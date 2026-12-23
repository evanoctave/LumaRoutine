/**
 * @file topic.h
 * @brief MQTT-style topic names and filters ('/' separates levels, '+' matches one level,
 *        a final '#' matches any number of levels).
 */
#ifndef GW_TOPIC_H
#define GW_TOPIC_H

#include <stdbool.h>

#define TOPIC_MAX_LEN 96

bool topic_name_valid(const char *topic);
bool topic_filter_valid(const char *filter);
bool topic_matches(const char *filter, const char *topic);

#endif /* GW_TOPIC_H */
