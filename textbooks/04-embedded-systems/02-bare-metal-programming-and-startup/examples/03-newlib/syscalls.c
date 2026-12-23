/* syscalls.c - the "operating system" underneath newlib, for a board that has none.
 *
 * newlib implements printf, malloc and friends in terms of a handful of low-level functions
 * (_write, _read, _sbrk, ...). On Linux those are system calls. On bare metal YOU provide them;
 * until you do, the link fails with "undefined reference to `_write'" and so on.
 *
 *   printf -> ... -> _write_r -> _write(1, buf, len)   -> bytes out of USART2
 *   malloc -> _malloc_r -> _sbrk_r -> _sbrk(increment) -> more of the RAM between .bss and stack
 */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include "uart_console.h"
#include "semihost.h"

int   _write(int fd, const char *buf, int len);
int   _read(int fd, char *buf, int len);
void *_sbrk(ptrdiff_t increment);
int   _close(int fd);
int   _fstat(int fd, struct stat *st);
int   _isatty(int fd);
int   _lseek(int fd, int offset, int whence);
void  _exit(int status);
int   _kill(int pid, int sig);
int   _getpid(void);

/* stdout and stderr both go to the console; there are no other files. */
int _write(int fd, const char *buf, int len)
{
    if (fd != 1 && fd != 2) {
        errno = EBADF;
        return -1;
    }
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            console_putc('\r');
        }
        console_putc(buf[i]);
    }
    return len;
}

int _read(int fd, char *buf, int len)
{
    (void)fd; (void)buf; (void)len;
    return 0;                               /* end of file: this example has no input */
}

/* The heap is the RAM between the end of .bss and the stack. `_ebss` comes from the linker
 * script. The stack grows down towards the heap and nothing but this check keeps them apart, so
 * refuse any request that would come within HEAP_STACK_GAP bytes of the current stack pointer. */
#define HEAP_STACK_GAP 1024u

void *_sbrk(ptrdiff_t increment)
{
    extern uint32_t _ebss;
    static uint8_t *heap_end;               /* current program break; 0 until the first call */
    uint8_t *stack_now = (uint8_t *)__builtin_frame_address(0);

    if (heap_end == NULL) {
        heap_end = (uint8_t *)&_ebss;
    }
    uint8_t *previous = heap_end;
    if (increment > 0 && (heap_end + increment + HEAP_STACK_GAP) > stack_now) {
        errno = ENOMEM;                     /* malloc() sees -1 and returns NULL */
        return (void *)-1;
    }
    heap_end += increment;
    return previous;
}

/* The rest exist only to satisfy the linker: there is no file system and no process model.
 * _exit, _kill and _getpid are referenced only if abort(), exit() or raise() get linked in. */
int _close(int fd)                         { (void)fd; return -1; }
int _fstat(int fd, struct stat *st)        { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd)                        { (void)fd; return 1; }   /* 1: line-buffer stdout */
int _lseek(int fd, int offset, int whence) { (void)fd; (void)offset; (void)whence; return 0; }
int _getpid(void)                          { return 1; }
int _kill(int pid, int sig)                { (void)pid; (void)sig; errno = EINVAL; return -1; }

void _exit(int status)
{
    semihost_exit(status);
    for (;;) { }
}
