/* Reference solution: single-threaded, non-blocking poll() server on 127.0.0.1. */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAX_CLIENTS 64
#define MAX_PAYLOAD 512
#define IN_CAP      (2 + MAX_PAYLOAD)
#define OUT_CAP     4096
#define MAX_REPLY   (2 + 1 + MAX_PAYLOAD)

struct conn {
    int fd;                      /* -1 = free slot */
    size_t in_len, out_len;
    int64_t last_ms;             /* last time a byte moved in either direction */
    uint8_t in[IN_CAP];
    uint8_t out[OUT_CAP];
};

static volatile sig_atomic_t stop_requested;
static uint64_t total;
static struct conn conns[MAX_CLIENTS];

static void on_signal(int sig) { (void)sig; stop_requested = 1; }

static int64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return flags < 0 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static void drop(struct conn *c)
{
    close(c->fd);
    c->fd = -1;
}

static void reply(struct conn *c, uint8_t status, const uint8_t *body, size_t n)
{
    uint8_t *p = c->out + c->out_len;
    size_t len = 1 + n;
    p[0] = (uint8_t)(len >> 8);
    p[1] = (uint8_t)len;
    p[2] = status;
    if (n > 0) {
        memcpy(p + 3, body, n);
    }
    c->out_len += 2 + len;
}

static void reply_total(struct conn *c)
{
    uint8_t be[8];
    for (int i = 0; i < 8; i++) {
        be[i] = (uint8_t)(total >> (56 - 8 * i));
    }
    reply(c, 0, be, sizeof be);
}

static void handle(struct conn *c, const uint8_t *payload, size_t len)
{
    const uint8_t *body = payload + 1;
    size_t n = len - 1;
    switch (payload[0]) {
    case 0x01:
        reply(c, 0, body, n);
        break;
    case 0x02:
        if (n != 4) {
            reply(c, 2, NULL, 0);
            break;
        }
        total += ((uint32_t)body[0] << 24) | ((uint32_t)body[1] << 16)
               | ((uint32_t)body[2] << 8) | (uint32_t)body[3];
        reply_total(c);
        break;
    case 0x03:
        if (n != 0) {
            reply(c, 2, NULL, 0);
            break;
        }
        reply_total(c);
        break;
    default:
        reply(c, 1, NULL, 0);
        break;
    }
}

/* Answer every complete frame for which there is output room. Returns -1 on a protocol error. */
static int process(struct conn *c)
{
    size_t off = 0;
    while (c->in_len - off >= 2 && OUT_CAP - c->out_len >= MAX_REPLY) {
        size_t len = ((size_t)c->in[off] << 8) | c->in[off + 1];
        if (len == 0 || len > MAX_PAYLOAD) {
            return -1;
        }
        if (c->in_len - off < 2 + len) {
            break;
        }
        handle(c, c->in + off + 2, len);
        off += 2 + len;
    }
    memmove(c->in, c->in + off, c->in_len - off);
    c->in_len -= off;
    return 0;
}

static void service(struct conn *c, short revents, int64_t now)
{
    if (revents & (POLLERR | POLLNVAL)) {
        drop(c);
        return;
    }
    if (revents & POLLOUT) {
        ssize_t n = write(c->fd, c->out, c->out_len);
        if (n > 0) {
            memmove(c->out, c->out + n, c->out_len - (size_t)n);
            c->out_len -= (size_t)n;
            c->last_ms = now;
        } else if (n < 0 && errno != EAGAIN && errno != EINTR) {
            drop(c);
            return;
        }
    }
    if ((revents & (POLLIN | POLLHUP)) && c->in_len < IN_CAP) {
        ssize_t n = read(c->fd, c->in + c->in_len, IN_CAP - c->in_len);
        if (n > 0) {
            c->in_len += (size_t)n;
            c->last_ms = now;
        } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) {
            drop(c);
            return;
        }
    }
    if (process(c) != 0) {
        drop(c);
    }
}

static void accept_one(int lfd, int64_t now)
{
    int fd = accept(lfd, NULL, NULL);
    if (fd < 0) {
        return;
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (conns[i].fd < 0) {
            if (set_nonblocking(fd) != 0) {
                break;
            }
            conns[i].fd = fd;
            conns[i].in_len = conns[i].out_len = 0;
            conns[i].last_ms = now;
            return;
        }
    }
    close(fd);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: tallyd <port> <idle_timeout_ms>\n");
        return 2;
    }
    long port = strtol(argv[1], NULL, 10);
    long idle_ms = strtol(argv[2], NULL, 10);
    if (port < 0 || port > 65535 || idle_ms <= 0) {
        fprintf(stderr, "tallyd: bad argument\n");
        return 2;
    }

    struct sigaction sa = { .sa_handler = on_signal };
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t alen = sizeof addr;
    if (lfd < 0
        || setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one) != 0
        || bind(lfd, (struct sockaddr *)&addr, sizeof addr) != 0
        || listen(lfd, 16) != 0
        || getsockname(lfd, (struct sockaddr *)&addr, &alen) != 0
        || set_nonblocking(lfd) != 0) {
        perror("tallyd");
        return 1;
    }
    printf("LISTENING %u\n", (unsigned)ntohs(addr.sin_port));
    fflush(stdout);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        conns[i].fd = -1;
    }
    while (!stop_requested) {
        struct pollfd pfd[MAX_CLIENTS + 1];
        struct conn *map[MAX_CLIENTS + 1];
        nfds_t n = 1;
        pfd[0] = (struct pollfd){ .fd = lfd, .events = POLLIN };
        for (int i = 0; i < MAX_CLIENTS; i++) {
            struct conn *c = &conns[i];
            if (c->fd < 0) {
                continue;
            }
            short ev = 0;
            if (c->out_len > 0) {
                ev |= POLLOUT;
            }
            /* Back-pressure: stop reading from a client whose replies are piling up. */
            if (c->in_len < IN_CAP && OUT_CAP - c->out_len >= MAX_REPLY) {
                ev |= POLLIN;
            }
            pfd[n] = (struct pollfd){ .fd = c->fd, .events = ev };
            map[n++] = c;
        }
        if (poll(pfd, n, 50) < 0 && errno != EINTR) {
            perror("poll");
            return 1;
        }
        int64_t now = now_ms();
        for (nfds_t i = 1; i < n; i++) {
            if (pfd[i].revents) {
                service(map[i], pfd[i].revents, now);
            }
            if (map[i]->fd >= 0 && now - map[i]->last_ms >= idle_ms) {
                drop(map[i]);
            }
        }
        if (pfd[0].revents & POLLIN) {
            accept_one(lfd, now);
        }
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (conns[i].fd >= 0) {
            drop(&conns[i]);
        }
    }
    close(lfd);
    return 0;
}
