<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

A command-line program for a person at a terminal. It depends only on the C++ standard library.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `app/main.cpp` | Arguments, printing, exit status | `greeting` |
| `greeting` (`include/`, `src/`) | Building the text; no I/O | C++ library |
| `tests/` | Unit tests of the library, without running the program | `greeting`, a test framework |

## Data flow

```mermaid
flowchart LR
    args[argv] -->|name| fmt[greeting::greet]
    fmt -->|std::string| out[stdout]
```

## Decisions

See [adr/](adr/). One line per decision here, with a link.

- [0001: record architecture decisions](adr/0001-record-architecture-decisions.md)

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
| A test framework is changed and behaves differently | Tests pass or fail for the wrong reason | Make one assertion fail on purpose after switching | Keep tests to the three macros in `tests/testing.hpp` |
