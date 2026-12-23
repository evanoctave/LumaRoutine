---
id: kb-shell-essentials
title: "Shell essentials"
type: note
domain: linux
tags: [linux, shell, bash, scripting]
difficulty: 1
status: draft
prerequisites: []
next: [kb-ssh-essentials]
verified: false
updated: 2026-12-23
aliases: [bash, shell scripting]
sources: [tb-6-01-linux-fundamentals-and-internals]
---

# Shell essentials

A **shell** reads a command line, expands variables and patterns, sets up redirections and runs programs. Most shell bugs come from the expansion step: an unquoted value is split on whitespace and then treated as a filename pattern.

| Syntax | Meaning |
|---|---|
| `"$var"` | expand, keep as one word |
| `'text'` | literal, no expansion |
| `$(cmd)` | substitute the command's output |
| `"$@"` | all script arguments, each kept separate |
| `>` `>>` `<` | write, append, read a file |
| `2>&1` | send stderr where stdout currently goes |
| `a | b` | stdout of `a` into stdin of `b` |
| `a && b`, `a || b` | run `b` on success / on failure |
| `$?` | exit status of the last command (0 is success) |
| `${var:-default}` | `default` if `var` is unset or empty |

A script skeleton:

```bash
#!/usr/bin/env bash
set -euo pipefail

src=${1:?usage: $0 SRC_DIR}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

find "$src" -type f -name '*.c' -print0 |
  while IFS= read -r -d '' f; do
    printf 'found %s\n' "$f"
  done
```

`-e` exits on an unhandled failure, `-u` rejects unset variables, `pipefail` makes a pipeline fail if any stage fails.

Daily tools: `grep -rn PATTERN DIR`, `find DIR -name '*.log'`, `less`, `tail -f`, `sort | uniq -c`, `xargs -0`, `du -sh`, `df -h`, `ps aux`, `ss -tlnp`, `man CMD`. Lint scripts with `shellcheck`.

## Pitfalls

- `rm -rf $dir/` with `dir` empty or unset. Quote it and use `${dir:?}`.
- Treating `set -e` as complete error handling: it does not fire for commands tested by `if`, `&&` or `||`, and `local x=$(cmd)` hides the failure of `cmd`.
- Changing a variable inside `cmd | while read ...`: the loop runs in a subshell, so the change is lost.
- `cmd 2>&1 >file` when both streams should reach the file; write `>file 2>&1`.
- Looping over `$(ls)`, which breaks on spaces.
- Assuming GNU options on macOS, whose tools (for example `sed -i`) behave differently and whose system bash is old.

## Related

- [[file-descriptors]]
- [[pipes-and-ipc]]
- [[ssh-essentials]]
- [[permissions-and-capabilities]]
- [[make-essentials]]
- [[sheet-linux-commands]]
- [[sheet-regex]]
