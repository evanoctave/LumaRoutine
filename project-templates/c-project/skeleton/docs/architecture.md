<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

A command-line program for a person at a terminal. It depends only on the C standard library.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `src/main.c` | Arguments, printing, exit status | `greeting` |
| `greeting` (`include/`, `src/`) | Formatting into a caller's buffer; no I/O, no heap | C library |
| `tests/` | Unit tests of the library, without running the program | `greeting`, `utest.h` |

## Data flow

```mermaid
flowchart LR
    args[argv] -->|name| fmt[greeting_format]
    fmt -->|text in a fixed buffer| out[stdout]
```

## Decisions

See [adr/](adr/). One line per decision here, with a link.

- [0001: record architecture decisions](adr/0001-record-architecture-decisions.md)

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| A name longer than the buffer | Output would be cut short | `greeting_format` returns false | `main` reports an error and exits non-zero |
