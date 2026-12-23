// Runs the device logic on the computer against a broker on 127.0.0.1. Time is simulated, so it
// does not sleep. MQTT itself is left to mosquitto_pub: no protocol code to maintain here.
#define _POSIX_C_SOURCE 200809L // NOLINT: the documented way to ask for popen

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device_logic.h"

static int usage(const char *program) {
    fprintf(stderr, "usage: %s [--port N] [--count N] [--device-id ID] [--dry-run]\n", program);
    return 2;
}

static long parse_number(const char *text, long max) {
    char *end = NULL;
    long value = strtol(text, &end, 10);
    return (end != text && *end == '\0' && value >= 1 && value <= max) ? value : -1;
}

// Produces @p count samples, one JSON document per line, as the firmware loop would.
static int publish_samples(FILE *out, uint32_t count) {
    sample_schedule_t schedule;
    link_t link;
    sample_schedule_init(&schedule, 0, 5000);
    link_init(&link, 1000, 60000);
    link_handle(&link, LINK_EVENT_WIFI_UP, 0);
    link_handle(&link, LINK_EVENT_MQTT_UP, 0);

    int status = 0;
    uint32_t seq = 0;
    for (uint32_t now = 0; seq < count; now += 100) {
        if (!sample_schedule_poll(&schedule, now)) {
            continue;
        }
        const telemetry_t sample = {seq++, now, 200000U}; // fixed stand-in reading
        char payload[TELEMETRY_PAYLOAD_SIZE];
        if (link_can_publish(&link) && telemetry_payload(payload, sizeof payload, &sample) > 0) {
            if (fprintf(out, "%s\n", payload) < 0) {
                status = 1;
            }
        }
    }
    return status;
}

int main(int argc, char **argv) {
    const char *device_id = "sim-01";
    long port = 1883;
    long count = 3;
    int dry_run = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dry-run") == 0) {
            dry_run = 1;
        } else if (i + 1 < argc && strcmp(argv[i], "--port") == 0) {
            port = parse_number(argv[++i], 65535);
        } else if (i + 1 < argc && strcmp(argv[i], "--count") == 0) {
            count = parse_number(argv[++i], 100000);
        } else if (i + 1 < argc && strcmp(argv[i], "--device-id") == 0) {
            device_id = argv[++i];
        } else {
            return usage(argv[0]);
        }
    }

    char topic[TELEMETRY_TOPIC_SIZE];
    // Validation also makes the identifier safe to place in the shell command below.
    if (port < 0 || count < 0 || telemetry_topic(topic, sizeof topic, device_id) < 0) {
        return usage(argv[0]);
    }

    FILE *out = stdout;
    if (!dry_run) {
        char command[160];
        snprintf(command, sizeof command, "mosquitto_pub -h 127.0.0.1 -p %ld -q 1 -t %s -l", port,
                 topic);
        signal(SIGPIPE, SIG_IGN);  // report a dead publisher as an error instead of dying
        out = popen(command, "w"); // NOLINT(cert-env33-c): every argument is validated
        if (out == NULL) {
            perror("popen");
            return 1;
        }
    }

    int status = publish_samples(out, (uint32_t)count);

    if (!dry_run && pclose(out) != 0) {
        fputs("mosquitto_pub failed; is the broker running and the client installed?\n", stderr);
        status = 1;
    }
    return status;
}
