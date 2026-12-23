/**
 * @file cmdparse.c
 * @brief Implementation of eos/cmdparse.h.
 */
#include "eos/cmdparse.h"

#include <string.h>

#define CHAR_CTRL_C 0x03
#define CHAR_DEL    0x7F

/* ---- tokenizer ------------------------------------------------------------------------- */

static bool is_separator(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char unescape(char c)
{
    switch (c) {
    case 'n': return '\n';
    case 'r': return '\r';
    case 't': return '\t';
    default:  return c;
    }
}

/*
 * Copy one word from *rd to *wr, removing quotes and backslashes. Removing characters is what
 * makes in-place work: the write position can never overtake the read position.
 */
static eos_status_t scan_word(char **rd, char **wr)
{
    char *r = *rd;
    char *w = *wr;
    bool quoted = false;

    while (*r != '\0' && (quoted || !is_separator(*r))) {
        if (*r == '"') {
            quoted = !quoted;
            r++;
        } else if (*r == '\\') {
            if (r[1] == '\0') {
                return EOS_ERR_FORMAT;
            }
            *w++ = unescape(r[1]);
            r += 2;
        } else {
            *w++ = *r++;
        }
    }
    *rd = r;
    *wr = w;
    return quoted ? EOS_ERR_FORMAT : EOS_OK;
}

eos_status_t eos_cmdparse_tokenize(char *line, char *argv[], size_t argv_cap, size_t *argc)
{
    if (line == NULL || argv == NULL || argc == NULL) {
        return EOS_ERR_ARG;
    }
    *argc = 0u;

    char *r = line;
    char *w = line;
    size_t count = 0u;

    for (;;) {
        while (is_separator(*r)) {
            r++;
        }
        if (*r == '\0') {
            break;
        }
        if (count == argv_cap) {
            return EOS_ERR_OVERFLOW;
        }
        argv[count++] = w;

        eos_status_t st = scan_word(&r, &w);
        if (st != EOS_OK) {
            return st;
        }
        /* Look at the delimiter before the NUL is written: they can be the same byte. */
        const bool more = *r != '\0';
        if (more) {
            r++;
        }
        *w++ = '\0';
        if (!more) {
            break;
        }
    }
    *argc = count;
    return EOS_OK;
}

/* ---- output ---------------------------------------------------------------------------- */

static bool is_initialized(const eos_cmdparse_t *cli)
{
    return cli != NULL && cli->cmds != NULL;
}

static void emit(eos_cmdparse_t *cli, const char *text, size_t len)
{
    if (len > 0u) {
        cli->write(cli->ctx, text, len);
    }
}

void eos_cmdparse_puts(eos_cmdparse_t *cli, const char *text)
{
    if (is_initialized(cli) && text != NULL) {
        emit(cli, text, strlen(text));
    }
}

/* Digits come out least significant first, so fill the buffer from its end. */
static void put_number(eos_cmdparse_t *cli, uint32_t magnitude, bool negative)
{
    char buf[11]; /* sign + 10 digits of UINT32_MAX */
    size_t pos = sizeof(buf);

    if (!is_initialized(cli)) {
        return;
    }
    do {
        buf[--pos] = (char)('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude != 0u);
    if (negative) {
        buf[--pos] = '-';
    }
    emit(cli, &buf[pos], sizeof(buf) - pos);
}

void eos_cmdparse_put_u32(eos_cmdparse_t *cli, uint32_t value)
{
    put_number(cli, value, false);
}

void eos_cmdparse_put_i32(eos_cmdparse_t *cli, int32_t value)
{
    /* Negate as unsigned: -INT32_MIN does not fit in int32_t. */
    uint32_t magnitude = (value < 0) ? 0u - (uint32_t)value : (uint32_t)value;
    put_number(cli, magnitude, value < 0);
}

/* ---- setup ----------------------------------------------------------------------------- */

static eos_status_t check_table(const eos_cmdparse_cmd_t *cmds, size_t num_cmds)
{
    for (size_t i = 0; i < num_cmds; i++) {
        const eos_cmdparse_cmd_t *cmd = &cmds[i];

        if (cmd->name == NULL || cmd->name[0] == '\0' || cmd->handler == NULL ||
            cmd->min_args > cmd->max_args || cmd->max_args >= EOS_CMDPARSE_MAX_ARGS) {
            return EOS_ERR_ARG;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(cmds[j].name, cmd->name) == 0) {
                return EOS_ERR_EXISTS;
            }
        }
    }
    return EOS_OK;
}

eos_status_t eos_cmdparse_init(eos_cmdparse_t *cli, const eos_cmdparse_cmd_t *cmds,
                               size_t num_cmds, char *line_buf, size_t line_size,
                               eos_cmdparse_write_fn write, void *ctx)
{
    if (cli == NULL) {
        return EOS_ERR_ARG;
    }
    *cli = (eos_cmdparse_t){0};
    if (cmds == NULL || num_cmds == 0u || line_buf == NULL || line_size < 2u || write == NULL) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = check_table(cmds, num_cmds);
    if (st != EOS_OK) {
        return st;
    }
    cli->cmds = cmds;
    cli->num_cmds = num_cmds;
    cli->line = line_buf;
    cli->line_size = line_size;
    cli->write = write;
    cli->ctx = ctx;
    return EOS_OK;
}

eos_status_t eos_cmdparse_set_echo(eos_cmdparse_t *cli, bool echo)
{
    if (cli == NULL) {
        return EOS_ERR_ARG;
    }
    if (!is_initialized(cli)) {
        return EOS_ERR_STATE;
    }
    cli->echo = echo;
    return EOS_OK;
}

eos_status_t eos_cmdparse_set_prompt(eos_cmdparse_t *cli, const char *prompt)
{
    if (cli == NULL) {
        return EOS_ERR_ARG;
    }
    if (!is_initialized(cli)) {
        return EOS_ERR_STATE;
    }
    cli->prompt = prompt;
    eos_cmdparse_puts(cli, prompt);
    return EOS_OK;
}

void *eos_cmdparse_context(const eos_cmdparse_t *cli)
{
    return (cli != NULL) ? cli->ctx : NULL;
}

/* ---- execution ------------------------------------------------------------------------- */

static const eos_cmdparse_cmd_t *find_command(const eos_cmdparse_t *cli, const char *name)
{
    for (size_t i = 0; i < cli->num_cmds; i++) {
        if (strcmp(cli->cmds[i].name, name) == 0) {
            return &cli->cmds[i];
        }
    }
    return NULL;
}

static void print_help_line(eos_cmdparse_t *cli, const eos_cmdparse_cmd_t *cmd, size_t width)
{
    eos_cmdparse_puts(cli, "  ");
    eos_cmdparse_puts(cli, cmd->name);
    for (size_t pad = strlen(cmd->name); pad < width + 2u; pad++) {
        eos_cmdparse_puts(cli, " ");
    }
    eos_cmdparse_puts(cli, cmd->help);
    eos_cmdparse_puts(cli, "\r\n");
}

static eos_status_t unknown_command(eos_cmdparse_t *cli, const char *name)
{
    eos_cmdparse_puts(cli, "error: unknown command '");
    eos_cmdparse_puts(cli, name);
    eos_cmdparse_puts(cli, "' (try 'help')\r\n");
    return EOS_ERR_NOT_FOUND;
}

static eos_status_t wrong_count(eos_cmdparse_t *cli, const char *name)
{
    eos_cmdparse_puts(cli, "error: wrong number of arguments for '");
    eos_cmdparse_puts(cli, name);
    eos_cmdparse_puts(cli, "'\r\n");
    return EOS_ERR_RANGE;
}

static eos_status_t builtin_help(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    if (argc > 2u) {
        return wrong_count(cli, "help");
    }
    if (argc == 2u) {
        const eos_cmdparse_cmd_t *cmd = find_command(cli, argv[1]);
        if (cmd == NULL) {
            return unknown_command(cli, argv[1]);
        }
        print_help_line(cli, cmd, strlen(cmd->name));
        return EOS_OK;
    }
    size_t width = 0u;
    for (size_t i = 0; i < cli->num_cmds; i++) {
        size_t n = strlen(cli->cmds[i].name);
        width = (n > width) ? n : width;
    }
    for (size_t i = 0; i < cli->num_cmds; i++) {
        print_help_line(cli, &cli->cmds[i], width);
    }
    return EOS_OK;
}

static eos_status_t run_command(eos_cmdparse_t *cli, size_t argc, char *const argv[])
{
    const eos_cmdparse_cmd_t *cmd = find_command(cli, argv[0]);

    if (cmd == NULL) {
        return (strcmp(argv[0], "help") == 0) ? builtin_help(cli, argc, argv)
                                              : unknown_command(cli, argv[0]);
    }
    const size_t args = argc - 1u;
    if (args < cmd->min_args || args > cmd->max_args) {
        eos_status_t st = wrong_count(cli, cmd->name);
        print_help_line(cli, cmd, strlen(cmd->name));
        return st;
    }
    eos_status_t st = cmd->handler(cli, argc, argv);
    if (st != EOS_OK) {
        eos_cmdparse_puts(cli, "error: ");
        eos_cmdparse_puts(cli, cmd->name);
        eos_cmdparse_puts(cli, ": ");
        eos_cmdparse_puts(cli, eos_status_str(st));
        eos_cmdparse_puts(cli, "\r\n");
    }
    return st;
}

eos_status_t eos_cmdparse_execute(eos_cmdparse_t *cli, char *line)
{
    if (cli == NULL || line == NULL) {
        return EOS_ERR_ARG;
    }
    if (!is_initialized(cli)) {
        return EOS_ERR_STATE;
    }
    char *argv[EOS_CMDPARSE_MAX_ARGS];
    size_t argc = 0u;
    eos_status_t st = eos_cmdparse_tokenize(line, argv, EOS_CMDPARSE_MAX_ARGS, &argc);

    if (st != EOS_OK) {
        eos_cmdparse_puts(cli, (st == EOS_ERR_OVERFLOW)
                                   ? "error: too many arguments\r\n"
                                   : "error: unterminated quote or trailing backslash\r\n");
        return st;
    }
    return (argc == 0u) ? EOS_OK : run_command(cli, argc, argv);
}

/* ---- line editor ----------------------------------------------------------------------- */

static void echo_text(eos_cmdparse_t *cli, const char *text)
{
    if (cli->echo) {
        eos_cmdparse_puts(cli, text);
    }
}

static void reset_line(eos_cmdparse_t *cli)
{
    cli->len = 0u;
    cli->overflow = false;
    eos_cmdparse_puts(cli, cli->prompt);
}

static eos_status_t finish_line(eos_cmdparse_t *cli)
{
    eos_status_t st;

    echo_text(cli, "\r\n");
    if (cli->overflow) {
        /* Running a truncated command could do something the user never asked for. */
        eos_cmdparse_puts(cli, "error: line too long\r\n");
        st = EOS_ERR_OVERFLOW;
    } else {
        cli->line[cli->len] = '\0';
        cli->busy = true; /* argv points into the buffer until the handler returns */
        st = eos_cmdparse_execute(cli, cli->line);
        cli->busy = false;
    }
    reset_line(cli);
    return st;
}

static void erase_one(eos_cmdparse_t *cli)
{
    /* After an overflow the line is already condemned; erasing cannot revive it. */
    if (cli->len > 0u && !cli->overflow) {
        cli->len--;
        echo_text(cli, "\b \b");
    }
}

static void append(eos_cmdparse_t *cli, char c)
{
    if (cli->overflow || cli->len >= cli->line_size - 1u) {
        cli->overflow = true;
        echo_text(cli, "\a");
        return;
    }
    cli->line[cli->len++] = c;
    if (cli->echo) {
        /* A tab is echoed as one space so that one backspace erases it on screen. */
        emit(cli, (c == '\t') ? " " : &c, 1u);
    }
}

eos_status_t eos_cmdparse_feed(eos_cmdparse_t *cli, char c)
{
    if (cli == NULL) {
        return EOS_ERR_ARG;
    }
    if (!is_initialized(cli)) {
        return EOS_ERR_STATE;
    }
    if (cli->busy) {
        return EOS_ERR_BUSY;
    }
    const bool after_cr = cli->last_cr;
    cli->last_cr = (c == '\r');

    if (c == '\n' && after_cr) {
        return EOS_OK; /* second half of CRLF */
    }
    if (c == '\r' || c == '\n') {
        return finish_line(cli);
    }
    if (c == '\b' || c == CHAR_DEL) {
        erase_one(cli);
    } else if (c == CHAR_CTRL_C) {
        echo_text(cli, "^C\r\n");
        reset_line(cli);
    } else if ((unsigned char)c >= 0x20u || c == '\t') {
        append(cli, c);
    }
    return EOS_OK;
}

/* ---- argument parsing ------------------------------------------------------------------ */

static int digit_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/*
 * Parse digits with an optional base prefix. The whole string is scanned even after an
 * overflow so that "99999999999x" is reported as malformed rather than as too large.
 */
static eos_status_t parse_magnitude(const char *s, uint32_t *out)
{
    uint32_t base = 10u;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16u;
        s += 2;
    } else if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) {
        base = 2u;
        s += 2;
    }
    if (*s == '\0') {
        return EOS_ERR_FORMAT;
    }

    uint32_t value = 0u;
    bool overflow = false;
    for (; *s != '\0'; s++) {
        int d = digit_value(*s);
        if (d < 0 || (uint32_t)d >= base) {
            return EOS_ERR_FORMAT;
        }
        if (value > (UINT32_MAX - (uint32_t)d) / base) {
            overflow = true; /* test before multiplying, so nothing ever wraps */
        } else {
            value = value * base + (uint32_t)d;
        }
    }
    if (overflow) {
        return EOS_ERR_RANGE;
    }
    *out = value;
    return EOS_OK;
}

eos_status_t eos_cmdparse_parse_u32(const char *text, uint32_t min, uint32_t max, uint32_t *out)
{
    if (text == NULL || out == NULL || min > max) {
        return EOS_ERR_ARG;
    }
    uint32_t value = 0u;
    eos_status_t st = parse_magnitude((*text == '+') ? text + 1 : text, &value);
    if (st != EOS_OK) {
        return st;
    }
    if (value < min || value > max) {
        return EOS_ERR_RANGE;
    }
    *out = value;
    return EOS_OK;
}

eos_status_t eos_cmdparse_parse_i32(const char *text, int32_t min, int32_t max, int32_t *out)
{
    if (text == NULL || out == NULL || min > max) {
        return EOS_ERR_ARG;
    }
    const bool negative = *text == '-';
    uint32_t magnitude = 0u;
    eos_status_t st = parse_magnitude((*text == '+' || negative) ? text + 1 : text, &magnitude);
    if (st != EOS_OK) {
        return st;
    }
    /* int64_t holds every candidate, so the range test needs no special cases. */
    const int64_t value = negative ? -(int64_t)magnitude : (int64_t)magnitude;
    if (value < min || value > max) {
        return EOS_ERR_RANGE;
    }
    *out = (int32_t)value;
    return EOS_OK;
}

eos_status_t eos_cmdparse_parse_hex(const char *text, uint8_t *buf, size_t cap, size_t *len)
{
    if (text == NULL || buf == NULL || len == NULL) {
        return EOS_ERR_ARG;
    }
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text += 2;
    }
    const size_t digits = strlen(text);
    if (digits == 0u || digits % 2u != 0u) {
        return EOS_ERR_FORMAT;
    }
    /* Validate everything first: a half-written buffer is a trap for the caller. */
    for (size_t i = 0; i < digits; i++) {
        if (digit_value(text[i]) < 0) {
            return EOS_ERR_FORMAT;
        }
    }
    if (digits / 2u > cap) {
        return EOS_ERR_OVERFLOW;
    }
    for (size_t i = 0; i < digits / 2u; i++) {
        unsigned high = (unsigned)digit_value(text[2u * i]);
        unsigned low = (unsigned)digit_value(text[2u * i + 1u]);
        buf[i] = (uint8_t)((high << 4) | low);
    }
    *len = digits / 2u;
    return EOS_OK;
}

/* ASCII-only, so that no locale or <ctype.h> is involved. `word` is lower case. */
static bool equals_ignoring_case(const char *text, const char *word)
{
    for (; *word != '\0'; text++, word++) {
        char c = *text;
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        if (c != *word) {
            return false;
        }
    }
    return *text == '\0';
}

eos_status_t eos_cmdparse_parse_bool(const char *text, bool *out)
{
    if (text == NULL || out == NULL) {
        return EOS_ERR_ARG;
    }
    if (equals_ignoring_case(text, "on") || equals_ignoring_case(text, "true")) {
        *out = true;
        return EOS_OK;
    }
    if (equals_ignoring_case(text, "off") || equals_ignoring_case(text, "false")) {
        *out = false;
        return EOS_OK;
    }
    return EOS_ERR_FORMAT;
}
