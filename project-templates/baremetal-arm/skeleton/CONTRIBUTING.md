<!-- Starter. Replace the commands with this project's real ones. -->

# Contributing to {{project_name}}

## Build and test

```sh
make            # cross-compile the debug image
make test       # host unit tests, then the emulation test under QEMU
make format-check analyze
```

## Changes

- One logical change per pull request, on a branch from `main`.
- Add a test that fails without the change.
- Format with the repository's `.clang-format` or `.editorconfig`.
- Commit subjects in the imperative ("Fix ring buffer wrap"); explain why in the body.
- Note user-visible changes under "Unreleased" in `CHANGELOG.md`.
- State what you did not test, especially anything that needs hardware.

## Reporting problems

Use the issue templates. Never paste credentials into an issue.
