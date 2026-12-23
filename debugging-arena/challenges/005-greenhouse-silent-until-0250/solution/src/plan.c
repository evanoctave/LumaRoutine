/* plan.c - plan file parser. */
#include "plan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_MAX_LEN 160u
#define SEPARATORS   " \t\r\n"

/* Whole-string decimal number in 0..limit. */
static int parse_number(const char *text, int limit, int *out)
{
    char *end;
    long  v = strtol(text, &end, 10);

    if (end == text || *end != '\0' || v < 0 || v > limit) {
        return -1;
    }
    *out = (int)v;
    return 0;
}

static int parse_options(registry_t *reg, rule_t *rule)
{
    char *token;

    while ((token = strtok(NULL, SEPARATORS)) != NULL) {
        char *value = strchr(token, '=');
        int   rc;

        if (value == NULL) {
            return -1;
        }
        *value++ = '\0';

        if (strcmp(token, "sensor") == 0) {
            rc = registry_resolve(reg, REG_SENSOR, value, &rule->sensor);
        } else if (strcmp(token, "output") == 0) {
            rc = registry_resolve(reg, REG_OUTPUT, value, &rule->output);
        } else if (strcmp(token, "alarm") == 0) {
            rc = registry_resolve(reg, REG_OUTPUT, value, &rule->alarm);
        } else if (strcmp(token, "on") == 0) {
            rc = parse_number(value, 600, &rule->on_below);
        } else if (strcmp(token, "off") == 0) {
            rc = parse_number(value, 600, &rule->off_above);
        } else if (strcmp(token, "alarm_below") == 0) {
            rc = parse_number(value, 600, &rule->alarm_below);
        } else if (strcmp(token, "max_on") == 0) {
            rc = parse_number(value, 100000, &rule->max_on);
        } else {
            rc = -1;
        }
        if (rc != 0) {
            return -1;
        }
    }
    return 0;
}

int plan_add_line(plan_t *plan, registry_t *reg, const char *line)
{
    char    copy[LINE_MAX_LEN];
    char   *word;
    rule_t  rule;

    if (strlen(line) >= sizeof copy) {
        return -1;
    }
    strcpy(copy, line);
    copy[strcspn(copy, "#")] = '\0';

    word = strtok(copy, SEPARATORS);
    if (word == NULL) {
        return 0;
    }
    if (strcmp(word, "rule") != 0 || plan->count == PLAN_MAX_RULES) {
        return -1;
    }

    memset(&rule, 0, sizeof rule);
    if (parse_options(reg, &rule) != 0) {
        return -1;
    }
    if (rule.sensor == NULL || rule.output == NULL || rule.off_above <= rule.on_below) {
        return -1;
    }
    plan->rules[plan->count++] = rule;
    return 0;
}

int plan_load(plan_t *plan, registry_t *reg, const char *path)
{
    char     line[LINE_MAX_LEN];
    unsigned number = 0;
    int      status = 0;
    FILE    *f = fopen(path, "r");

    if (f == NULL) {
        perror(path);
        return -1;
    }
    memset(plan, 0, sizeof *plan);
    while (status == 0 && fgets(line, sizeof line, f) != NULL) {
        number++;
        if (plan_add_line(plan, reg, line) != 0) {
            fprintf(stderr, "%s:%u: bad rule\n", path, number);
            status = -1;
        }
    }
    fclose(f);
    return status;
}
