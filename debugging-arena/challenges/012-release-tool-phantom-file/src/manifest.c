#include "manifest.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "path.h"

/* A piece of the input text: not terminated, not owned. */
typedef struct {
    const char *ptr;
    size_t      len;
} slice_t;

static int is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static slice_t trim(slice_t s)
{
    while (s.len > 0u && is_blank(s.ptr[0])) {
        s.ptr++;
        s.len--;
    }
    while (s.len > 0u && is_blank(s.ptr[s.len - 1u])) {
        s.len--;
    }
    return s;
}

/* Split s at the first occurrence of sep. Returns 0 if sep does not occur. */
static int split_at(slice_t s, char sep, slice_t *left, slice_t *right)
{
    const char *hit = memchr(s.ptr, sep, s.len);
    if (hit == NULL) {
        return 0;
    }
    left->ptr = s.ptr;
    left->len = (size_t)(hit - s.ptr);
    right->ptr = hit + 1;
    right->len = s.len - left->len - 1u;
    return 1;
}

static int name_is_legal(slice_t s)
{
    if (s.len == 0u) {
        return 0;
    }
    for (size_t i = 0; i < s.len; i++) {
        char c = s.ptr[i];
        int  ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

static int has_blank(slice_t s)
{
    for (size_t i = 0; i < s.len; i++) {
        if (is_blank(s.ptr[i])) {
            return 1;
        }
    }
    return 0;
}

static int parse_u32(slice_t s, uint32_t *value)
{
    char  digits[24];
    char *end;

    if (s.len == 0u || s.len >= sizeof digits || s.ptr[0] == '-' || s.ptr[0] == '+') {
        return 0;
    }
    memcpy(digits, s.ptr, s.len);
    digits[s.len] = '\0';

    errno = 0;
    unsigned long long v = strtoull(digits, &end, 0);
    if (errno != 0 || *end != '\0' || v > 0xFFFFFFFFull) {
        return 0;
    }
    *value = (uint32_t)v;
    return 1;
}

static int slice_equals(slice_t s, const char *text)
{
    return strlen(text) == s.len && memcmp(text, s.ptr, s.len) == 0;
}

static int parse_line(manifest_t *m, arena_t *strings, slice_t line, const char *base_dir)
{
    slice_t body, comment, name, rest, file, addr;

    if (split_at(line, '#', &body, &comment)) {
        line = body;
    }
    line = trim(line);
    if (line.len == 0u) {
        return MAN_OK;
    }
    if (!split_at(line, '=', &name, &rest)) {
        return MAN_ERR_SYNTAX;
    }
    name = trim(name);
    if (!name_is_legal(name)) {
        return MAN_ERR_NAME;
    }
    for (size_t i = 0; i < m->count; i++) {
        if (slice_equals(name, m->entry[i].name)) {
            return MAN_ERR_NAME;
        }
    }

    uint32_t load_addr = 0;
    int      has_addr = split_at(rest, '@', &file, &addr);
    if (has_addr) {
        if (!parse_u32(trim(addr), &load_addr)) {
            return MAN_ERR_ADDR;
        }
    } else {
        file = rest;
    }
    file = trim(file);
    if (file.len == 0u || has_blank(file)) {
        return MAN_ERR_SYNTAX;
    }
    if (m->count >= MANIFEST_MAX_ENTRIES) {
        return MAN_ERR_FULL;
    }

    manifest_entry_t *e = &m->entry[m->count];
    e->name = arena_strndup(strings, name.ptr, name.len);
    if (e->name == NULL) {
        return MAN_ERR_NOMEM;
    }
    e->path = path_join(strings, base_dir, file.ptr, file.len);
    if (e->path == NULL) {
        return MAN_ERR_NOMEM;
    }
    e->load_addr = load_addr;
    e->has_addr = has_addr;
    m->count++;
    return MAN_OK;
}

int manifest_parse(manifest_t *m, arena_t *strings, const char *text, const char *base_dir,
                   int *err_line)
{
    int line_no = 0;

    m->count = 0;
    while (*text != '\0') {
        slice_t     line;
        const char *eol = strchr(text, '\n');

        line.ptr = text;
        line.len = (eol != NULL) ? (size_t)(eol - text) : strlen(text);
        line_no++;

        int rc = parse_line(m, strings, line, base_dir);
        if (rc != MAN_OK) {
            if (err_line != NULL) {
                *err_line = line_no;
            }
            return rc;
        }
        text += line.len;
        if (*text == '\n') {
            text++;
        }
    }
    return MAN_OK;
}

const manifest_entry_t *manifest_find(const manifest_t *m, const char *name)
{
    for (size_t i = 0; i < m->count; i++) {
        if (strcmp(m->entry[i].name, name) == 0) {
            return &m->entry[i];
        }
    }
    return NULL;
}

const char *manifest_strerror(int code)
{
    switch (code) {
    case MAN_OK:         return "ok";
    case MAN_ERR_SYNTAX: return "expected '<name> = <file> [@ <address>]'";
    case MAN_ERR_NAME:   return "illegal or duplicate image name";
    case MAN_ERR_ADDR:   return "bad load address";
    case MAN_ERR_FULL:   return "too many entries";
    case MAN_ERR_NOMEM:  return "out of string memory";
    default:             return "unknown error";
    }
}
