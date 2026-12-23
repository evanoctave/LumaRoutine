/* Tests for the hubd configuration loader. Do not edit - fix the code under src/ instead. */
#include "harness.h"

#include "config.h"
#include "endpoint.h"

/* Load a configuration from a string, through a temporary file. */
static int load_text(config_t *cfg, const char *text, char *err, size_t errlen)
{
    FILE *f = tmpfile();
    int   rc;

    if (f == NULL) {
        perror("tmpfile");
        exit(2);
    }
    fputs(text, f);
    rewind(f);
    rc = config_load_stream(cfg, f, err, errlen);
    fclose(f);
    return rc;
}

static void endpoint_split_on_caller_buffers(void)
{
    char        a[] = "broker.example.com:8883";
    char        b[] = "10.0.0.7";
    char        c[] = "broker:";
    char        d[] = ":1883";
    char        e[] = "broker:70000";
    char        f[] = "broker:18x3";
    const char *host = NULL;
    int         port = 0;

    CHECK_INT(0, endpoint_split(a, &host, &port, 1883));
    CHECK_STR("broker.example.com", host);
    CHECK_INT(8883, port);

    CHECK_INT(0, endpoint_split(b, &host, &port, 1883));
    CHECK_STR("10.0.0.7", host);
    CHECK_INT(1883, port);

    CHECK_INT(-1, endpoint_split(c, &host, &port, 1883));
    CHECK_INT(-1, endpoint_split(d, &host, &port, 1883));
    CHECK_INT(-1, endpoint_split(e, &host, &port, 1883));
    CHECK_INT(-1, endpoint_split(f, &host, &port, 1883));
}

static void full_configuration(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";

    CHECK_INT(0, load_text(&cfg,
                           "# written by the installer\n"
                           "site         = lab3-east\n"
                           "topic_prefix = plant/lab3\n"
                           "upstream     = broker.example.com:8883\n"
                           "spool_dir    = /data/spool\n"
                           "interval_s   = 15\n"
                           "log_level    = debug\n",
                           err, sizeof err));
    CHECK_STR("", err);
    CHECK_STR("lab3-east", cfg.site);
    CHECK_STR("plant/lab3", cfg.topic_prefix);
    CHECK_STR("broker.example.com", cfg.upstream_host);
    CHECK_INT(8883, cfg.upstream_port);
    CHECK_STR("/data/spool", cfg.spool_dir);
    CHECK_INT(15, cfg.interval_s);
    CHECK_INT(LOG_DEBUG, cfg.log_level);
    config_free(&cfg);
}

static void errors_are_reported_with_line_numbers(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";

    CHECK_INT(-1, load_text(&cfg, "site = a\nsight = b\n", err, sizeof err));
    CHECK_STR("line 2: unknown key 'sight'", err);

    CHECK_INT(-1, load_text(&cfg, "upstream = broker.example.com:0\n", err, sizeof err));
    CHECK(strstr(err, "upstream") != NULL);

    CHECK_INT(-1, load_text(&cfg, "\n\ninterval_s = 0\n", err, sizeof err));
    CHECK_STR("line 3: interval_s must be 1..3600", err);

    CHECK_INT(-1, load_text(&cfg, "spool_dir = spool\n", err, sizeof err));
    CHECK(strstr(err, "absolute") != NULL);
}

static void upstream_without_port_gets_default_port(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";

    CHECK_INT(0, load_text(&cfg, "upstream = mqtt.example.net\n", err, sizeof err));
    CHECK_STR("mqtt.example.net", cfg.upstream_host);
    CHECK_INT(CONFIG_DEFAULT_PORT, cfg.upstream_port);
    config_free(&cfg);
}

static void check_all_defaults(const config_t *cfg)
{
    CHECK_STR("unnamed", cfg->site);
    CHECK_STR("sensors", cfg->topic_prefix);
    CHECK_STR("localhost", cfg->upstream_host);
    CHECK_INT(1883, cfg->upstream_port);
    CHECK_STR("/var/spool/hubd", cfg->spool_dir);
    CHECK_INT(30, cfg->interval_s);
    CHECK_INT(LOG_INFO, cfg->log_level);
}

static void quick_start_configuration(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";

    CHECK_INT(0, load_text(&cfg, "site       = greenhouse-2\ninterval_s = 60\n", err, sizeof err));
    CHECK_STR("", err);
    CHECK_STR("greenhouse-2", cfg.site);
    CHECK_INT(60, cfg.interval_s);
    CHECK_STR("sensors", cfg.topic_prefix);
    CHECK_STR("localhost", cfg.upstream_host);
    CHECK_INT(1883, cfg.upstream_port);
    CHECK_STR("/var/spool/hubd", cfg.spool_dir);
    config_free(&cfg);
}

static void empty_file_means_all_defaults(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";

    CHECK_INT(0, load_text(&cfg, "", err, sizeof err));
    check_all_defaults(&cfg);
    config_free(&cfg);

    CHECK_INT(0, load_text(&cfg, "# nothing but a comment\n\n", err, sizeof err));
    check_all_defaults(&cfg);
    config_free(&cfg);
}

/* hubd reloads on SIGHUP: the defaults must be the same on every load. */
static void defaults_survive_reloads(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";
    int      round;

    for (round = 0; round < 3; round++) {
        CHECK_INT(0, load_text(&cfg, "log_level = warn\n", err, sizeof err));
        CHECK_STR("localhost", cfg.upstream_host);
        CHECK_INT(1883, cfg.upstream_port);
        CHECK_STR("sensors", cfg.topic_prefix);
        CHECK_INT(LOG_WARN, cfg.log_level);
        config_free(&cfg);

        CHECK_INT(0, load_text(&cfg, "upstream = 192.0.2.10:1884\n", err, sizeof err));
        CHECK_STR("192.0.2.10", cfg.upstream_host);
        CHECK_INT(1884, cfg.upstream_port);
        config_free(&cfg);
    }

    CHECK_INT(0, load_text(&cfg, "", err, sizeof err));
    check_all_defaults(&cfg);
    config_free(&cfg);
}

static void print_shows_effective_upstream(void)
{
    config_t cfg;
    char     err[CONFIG_ERR_LEN] = "";
    char     text[512];
    FILE    *out = tmpfile();
    size_t   n;

    if (out == NULL) {
        perror("tmpfile");
        exit(2);
    }
    CHECK_INT(0, load_text(&cfg, "site = shed\n", err, sizeof err));
    config_print(&cfg, out);
    rewind(out);
    n = fread(text, 1, sizeof text - 1, out);
    text[n] = '\0';
    CHECK_STR("site         = shed\n"
              "topic_prefix = sensors\n"
              "upstream     = localhost:1883\n"
              "spool_dir    = /var/spool/hubd\n"
              "interval_s   = 30\n"
              "log_level    = info\n",
              text);
    fclose(out);
    config_free(&cfg);
}

int main(void)
{
    RUN_CASE(endpoint_split_on_caller_buffers);
    RUN_CASE(full_configuration);
    RUN_CASE(errors_are_reported_with_line_numbers);
    RUN_CASE(upstream_without_port_gets_default_port);
    RUN_CASE(quick_start_configuration);
    RUN_CASE(empty_file_means_all_defaults);
    RUN_CASE(defaults_survive_reloads);
    RUN_CASE(print_shows_effective_upstream);
    return h_report();
}
