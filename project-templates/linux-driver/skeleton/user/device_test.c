/*
 * Exercise a loaded module through /dev. Exit status: 0 all checks passed,
 * 1 a check failed, 2 the device could not be opened.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "{{project_slug}}_ioctl.h"

static int failures;

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    failures += !ok;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/dev/{{project_slug}}";
    const char msg[] = "hello";
    char back[sizeof msg] = {0};
    struct chardev_info info = {0};
    int fd = open(path, O_RDWR);

    if (fd < 0) {
        fprintf(stderr, "cannot open %s: %s\n", path, strerror(errno));
        return 2;
    }
    check(ioctl(fd, CHARDEV_IOC_CLEAR) == 0, "clear");
    check(write(fd, msg, sizeof msg) == (ssize_t)sizeof msg, "write");
    check(lseek(fd, 0, SEEK_SET) == 0, "seek to start");
    check(read(fd, back, sizeof back) == (ssize_t)sizeof back && memcmp(back, msg, sizeof msg) == 0,
          "read back what was written");
    check(ioctl(fd, CHARDEV_IOC_GET_INFO, &info) == 0 && info.length == sizeof msg,
          "info reports the length");
    check(lseek(fd, (off_t)info.capacity, SEEK_SET) == (off_t)info.capacity &&
              write(fd, msg, 1) == -1 && errno == ENOSPC,
          "write past the end fails with ENOSPC");
    check(ioctl(fd, _IO(CHARDEV_IOC_MAGIC, 0x7f)) == -1 && errno == ENOTTY,
          "unknown ioctl fails with ENOTTY");
    close(fd);
    return failures ? 1 : 0;
}
