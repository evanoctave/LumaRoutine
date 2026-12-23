/**
 * @file fio.h
 * @brief File access layer: fopen/fclose wrappers that know which files are open.
 *
 * Every file in this project is opened with fio_open() and closed with fio_close(). The
 * returned handle is an ordinary `FILE *`; use fread, fseek, ftell... on it as usual. In
 * return the program (and its tests) can ask how many files are open right now and list them.
 *
 * Not thread-safe. READ-ONLY part of the challenge kit. Do not edit.
 */
#ifndef FIO_H
#define FIO_H

#include <stddef.h>
#include <stdio.h>

/** Open a file exactly like fopen(). Returns NULL and leaves errno set on failure. */
FILE *fio_open(const char *path, const char *mode);

/** Close a file opened with fio_open(), exactly like fclose(). fio_close(NULL) returns EOF.
 *  A handle that did not come from fio_open() (or was closed already) aborts with a message. */
int fio_close(FILE *file);

/** Number of files currently open through this layer. */
size_t fio_open_count(void);

/** Number of successful fio_open() calls since start; also the serial of the newest handle. */
unsigned long fio_total_opens(void);

/** Print one line per open file, oldest first: serial number, mode, path. */
void fio_dump_open(FILE *out);

#endif /* FIO_H */
