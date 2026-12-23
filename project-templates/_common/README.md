# Shared template assets

Ready-to-copy files for the project templates. This directory is not a template itself.
"All" means every template; "CMake" means C and C++ templates built with CMake.

| File | Purpose | Copy into (destination) |
|---|---|---|
| `.editorconfig` | Editor whitespace rules | All (root) |
| `.clang-format` | LLVM-based, 4 spaces, 100 columns | C, C++, firmware (root) |
| `.clang-tidy` | Static analysis checks for C and C++ | C, C++, firmware (root) |
| `gitignore/c-cpp.gitignore` | C/C++ build outputs | C, C++, firmware (append to `.gitignore`) |
| `gitignore/python.gitignore` | Python caches and environments | Python (append to `.gitignore`) |
| `gitignore/embedded.gitignore` | Firmware images, ESP-IDF files, secrets header | Firmware (append to `.gitignore`) |
| `gitignore/kicad.gitignore` | KiCad local state and backups | PCB and hardware (append to `.gitignore`) |
| `LICENSE-MIT` | MIT licence with `{{year}}`, `{{author}}` | All that want MIT (`LICENSE`) |
| `github/ISSUE_TEMPLATE/bug_report.md` | Reproducible bug reports | All on GitHub (`.github/ISSUE_TEMPLATE/`) |
| `github/ISSUE_TEMPLATE/feature_request.md` | Problem-first requests | All on GitHub (`.github/ISSUE_TEMPLATE/`) |
| `github/PULL_REQUEST_TEMPLATE.md` | What changed and what was checked | All on GitHub (`.github/`) |
| `github/workflows/ci-cmake.yml` | gcc and clang matrix, ASan and UBSan job | CMake, host-buildable (`.github/workflows/`) |
| `github/workflows/ci-python.yml` | pytest on two Python versions | Python (`.github/workflows/`) |
| `github/workflows/release-on-tag.yml` | Test, then release on a `v*.*.*` tag | CMake; others after editing the test step (`.github/workflows/`) |
| `docs/architecture.md` | Context, components, data flow, decisions, risks | Applications, services, firmware (`docs/`) |
| `docs/adr/0001-record-architecture-decisions.md` | First decision record | Same as above (`docs/adr/`) |
| `docker/Dockerfile.cpp.dev` | Debian bookworm C/C++ toolchain, non-root | C, C++ (`Dockerfile.dev`) |
| `docker/Dockerfile.arm.dev` | Debian bookworm ARM toolchain and QEMU, non-root | ARM firmware (`Dockerfile.dev`) |
| `vscode/launch.native.json` | Debug a host binary with gdb | C, C++ (`.vscode/launch.json`) |
| `vscode/launch.remote.json` | Attach to a GDB server (QEMU or probe) | Firmware (`.vscode/launch.json`) |
| `CONTRIBUTING.md` | Contribution rules starter; edit the commands for non-CMake | All shared projects (root) |
| `CHANGELOG.md` | Changelog starter | All (root) |

## Using them in a template

- Files go under the template's `skeleton/`; rename or relocate as the last column says.
- The placeholders used here are `{{project_name}}`, `{{project_slug}}`, `{{description}}`,
  `{{author}}` and `{{year}}`. GitHub expressions are written `${{ x }}`, with spaces, and must
  be left as they are by the generator.
- `LICENSE-MIT` has no header comment, so that the licence text stays exact.
- The executable name in the launch files assumes it equals `{{project_slug}}`.

## Verification

Run on the Ubuntu 24.04 x86-64 build machine:

- The workflows and both clang configurations load with `yaml.safe_load_all`; so does the issue
  template front matter. Both launch files parse as JSON once comment lines are removed.
- `clang-format` 18 accepts `.clang-format` (`--dump-config`).
- `clang-tidy` 18 `--verify-config` reports no errors, and a trivial C and C++ file give no findings.
- The build and test commands of `ci-cmake.yml`, including the sanitizer flags, passed on a
  one-file scratch project with gcc and clang.

Not verified: the workflows have never run on GitHub Actions; the Dockerfiles have not been built
(no Docker daemon); the launch files have not been opened in VS Code; the gitignore fragments and
`.editorconfig` were not exercised; nothing was run on hardware.
