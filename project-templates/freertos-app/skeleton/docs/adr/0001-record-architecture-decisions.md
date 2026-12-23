<!-- First ADR; copy its headings for later ones and number them in order. -->

# 1. Record architecture decisions

- Status: accepted
- Year: {{year}}

## Context

The reasons behind a design are forgotten quickly, and code shows only the result.

## Decision

Each decision that is costly to reverse gets a short file in `docs/adr/` with status, context,
decision and consequences. Accepted records are not rewritten; a new record supersedes an old one,
and the old one's status says which.

## Consequences

Writing takes a few minutes per decision. Later readers can tell whether the original reasons
still hold before changing something.
