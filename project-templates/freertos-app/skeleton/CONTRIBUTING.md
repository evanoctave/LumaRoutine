# Contributing to {{project_name}}

## Build and test

```sh
bash scripts/fetch_freertos.sh
make test SAN=1
make format-check lint
```

## Changes

- One logical change per pull request, on a branch from `main`.
- Add a test that fails without the change.
- Never edit files under `third_party/`; change the pinned release instead.
- Commit subjects in the imperative ("Add sensor task"); explain why in the body.
- Note user-visible changes under "Unreleased" in `CHANGELOG.md`.
- State what you did not test, especially anything that needs hardware.

## Reporting problems

Use the issue templates. Never paste credentials into an issue.
