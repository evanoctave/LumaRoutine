# Template: c-project

A C11 command-line project: a small library (`greeting_format`), a program that uses it, and unit
tests. It is a starting point; replace the example with your own code.

```sh
python3 scripts/render_template.py c-project "My Tool" --dir ~/code/my-tool
```

Variables: `project_name`, `description`, `author` (`project_slug` and `year` are derived).

## What the generated project contains

- CMake presets `debug`, `release`, `asan-ubsan`, `cross-aarch64`, and a thin `Makefile`.
- Warnings as errors; format, `tidy`, `cppcheck` and Doxygen targets.
- A vendored single-header test framework with its licence notice (a copy of
  `reusable-libraries/c/test-framework/utest.h` with only the guard and licence line changed).
- GitHub Actions: gcc and clang matrix, sanitizers, static analysis, ARM64 cross-build under
  QEMU, and a release on version tags.
- `Dockerfile.dev`, VS Code and gdb debug configuration, licence, changelog, contribution guide,
  issue and pull-request templates, architecture note and first ADR.

Shared files come from `../_common/`. The adaptations are: debug-preset path in `launch.json`,
Doxygen added to the Dockerfile, extra CI jobs, and `make` commands in `CONTRIBUTING.md`.

## Verification

Date: 2026-12-23, Ubuntu 24.04 x86-64.

```sh
python3 scripts/render_template.py --verify c-project
python3 scripts/render_template.py c-project "Other Name" --dir "$(mktemp -d)/p"
# then, inside the generated directory:
make format-check && make docs && make tidy && make cppcheck
make test && make asan && make release && make cross
CC=clang make test            # after `make clean`
gdb -batch -x debug.gdb --args build/debug/other-name Ada
python3 scripts/validate_content.py project-templates/c-project   # from the repository root
```

Tools: gcc 13.3.0, clang / clang-format / clang-tidy 18.1.3, CMake 3.28.3, GNU Make 4.3,
cppcheck 2.13.0, Doxygen 1.9.8, aarch64-linux-gnu-gcc 13.3.0, qemu-aarch64 8.2.2, gdb 15.1.

Results:

- `--verify`: PASS. Every command above succeeded. The `gdb` script stopped in
  `greeting_format` and printed a backtrace.
- A deliberately wrong greeting made `make test` exit non-zero.
- The cross preset produced an ARM aarch64 executable and its tests passed under QEMU.
- The build and test commands of the CI matrix and sanitizer jobs passed locally.
- The workflow files parse as YAML. No placeholder or `demo-project` text remained in the
  "Other Name" generation.

## Not verified

- GitHub Actions: neither `ci.yml` nor `release.yml` has ever run.
- `Dockerfile.dev` has not been built (no Docker daemon), so neither has its package list.
- macOS (Apple clang, Homebrew commands, lldb) and arm64 build hosts.
- CMake 3.21, the declared minimum; only 3.28.3 was used.
- `.vscode/launch.json` has not been opened in VS Code.
- The issue and pull-request templates have not been rendered by GitHub.
- Nothing has run on physical hardware; the ARM64 tests ran only under emulation.
