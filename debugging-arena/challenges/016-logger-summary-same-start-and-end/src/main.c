/* dlreport - print the per-session summary of a data-logger text log. */
#include <stdio.h>

#include "report.h"
#include "session.h"

int main(int argc, char **argv)
{
    static session_log_t log;      /* ~1 KiB; static keeps it off the stack */

    if (argc != 2) {
        fprintf(stderr, "usage: %s LOGFILE\n", argv[0]);
        return 2;
    }
    FILE *fp = fopen(argv[1], "r");
    if (fp == NULL) {
        perror(argv[1]);
        return 1;
    }
    slog_init(&log);
    (void)slog_load(&log, fp);
    fclose(fp);

    return (report_write(&log, stdout) > 0) ? 0 : 1;
}
