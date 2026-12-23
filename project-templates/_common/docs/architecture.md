<!-- Keep this short and current. Record why, and link ADRs for individual decisions. -->

# {{project_name}}: architecture

{{description}}

## Context

Who or what uses the system, what it depends on, and what is out of scope.

## Components

| Component | Responsibility | Depends on |
|---|---|---|

## Data flow

Placeholder diagram: replace the nodes with the real components and label each edge with the data.

```mermaid
flowchart LR
    input[Input] -->|raw data| core[Core logic]
    core -->|result| output[Output]
```

## Decisions

See [adr/](adr/). One line per decision here, with a link.

## Risks

| Risk | Effect if it happens | How we would notice | Mitigation |
|---|---|---|---|
