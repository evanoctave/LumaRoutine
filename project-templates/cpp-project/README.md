# Template: cpp-project

A C++20 project split into a library (`greeting::greet`), an application and tests. It is a
starting point; replace the example with your own code.

```sh
python3 scripts/render_template.py cpp-project "My Tool" --dir ~/code/my-tool
```

Variables: `project_name`, `description`, `author` (`project_slug` and `year` are derived).

## What the generated project contains

- CMake presets `debug`, `release`, `asan-ubsan`, and a thin `Makefile`.
- Warnings as errors, clang-format and clang-tidy targets.
- A tiny dependency-free test runner by default; `-DTEST_FRAMEWORK=catch2` or `googletest`
  fetches that framework instead (Catch2 v3.5.2, GoogleTest v1.14.0).
- GitHub Actions: gcc and clang matrix, sanitizers, format and tidy, and a release on tags.
- `Dockerfile.dev`, VS Code and gdb debug configuration, licence, changelog, contribution guide,
  issue and pull-request templates, architecture note and first ADR.

There is no Doxygen, cppcheck or cross-compilation target; `../c-project` shows all three.
Shared files come from `../_common/`.

## Verification

Date: 2026-12-23, Ubuntu 24.04 x86-64.

```sh
python3 scripts/render_template.py --verify cpp-project
python3 scripts/render_template.py cpp-project "Other Name" --dir "$(mktemp -d)/p"
# then, inside the generated directory:
make format-check && make tidy && make test && make asan && make release
cmake -B bc && cmake --build bc && ctest --test-dir bc      # with CXX=clang++
for fw in catch2 googletest minitest; do
  cmake -B fw-$fw -DTEST_FRAMEWORK=$fw && cmake --build fw-$fw &&
  ctest --test-dir fw-$fw && cmake --build fw-$fw --target tidy
done
gdb -batch -x debug.gdb --args build/debug/other-name Ada
python3 scripts/validate_content.py project-templates/cpp-project   # from the repository root
```

Tools: g++ 13.3.0, clang / clang-format / clang-tidy 18.1.3, CMake 3.28.3, GNU Make 4.3,
gdb 15.1.

Results:

- `--verify`: PASS. Every command above succeeded, including the download of both optional
  frameworks and both example tests under each.
- A deliberately wrong greeting made `make test` exit non-zero and print both values.
- The CI sanitizer flags passed locally with clang++.
- No placeholder or `demo-project` text remained in the "Other Name" generation.

## Not verified

- GitHub Actions: neither `ci.yml` nor `release.yml` has ever run.
- `Dockerfile.dev` has not been built (no Docker daemon).
- macOS (Apple clang, Homebrew commands, lldb) and arm64 build hosts.
- Catch2 and GoogleTest with clang or with the sanitizer preset; only g++ without sanitizers.
- CMake 3.21, the declared minimum, and compilers older than those listed. Below CMake 3.25 the
  `SYSTEM` option has no effect, so warnings in fetched headers might fail the build.
- `.vscode/launch.json` has not been opened in VS Code.
- The issue and pull-request templates have not been rendered by GitHub.
- Nothing has run on physical hardware.
