# {{project_name}}: architecture

{{description}}

## Context

One process on an embedded Linux board, started by systemd. The kernel owns the hardware; the
program reaches it through files in sysfs and never maps registers itself.

## Components

| Component | Responsibility | Depends on |
|---|---|---|
| `main.c` | Parse options, pick the backend, report errors | the two below |
| `blink.c` | Behaviour: what happens and in what order | `board.h` only |
| `board_linux.c` | LED class files and `nanosleep` | the kernel's sysfs ABI |
| `tests/board_mock.c` | Record calls, inject failures, never sleep | `board.h` only |

## Data flow

```mermaid
flowchart LR
    main[main.c] -->|count, period| logic[blink.c]
    logic -->|led_set, delay_ms| iface{{ "board.h" }}
    iface --> real[board_linux.c] -->|brightness value| sysfs["/sys/class/leds"]
    iface --> mock[board_mock.c] -->|event log| tests[tests]
```

## Decisions

See [adr/](adr/).

## Risks

| Risk | Effect | How we would notice | Mitigation |
|---|---|---|---|
| Fake sysfs differs from the real one | Tests pass, board fails | Only on the board | Try every change on hardware before relying on it |
| Board's C library older than the build's | Program does not start | Loader error naming a `GLIBC_` version | Build against the target's sysroot |
| LED name differs between boards or images | Service fails | `systemctl status`, journal | Name set in `/etc/default/` |
