# Schedule plan format (version 2)

A plan is UTF-8 text, one directive per line. Lines are at most 1023 bytes.

| Line | Meaning |
|---|---|
| empty, or starting with `#` | ignored |
| `job NAME every PERIOD run COMMAND` | define a job. `NAME`: 1..31 characters from `A-Z a-z 0-9 - _ .`; `PERIOD`: a positive integer followed by `s`, `m` or `h`, at most 7 days; `COMMAND`: the rest of the line, 1..159 bytes |
| `include NAME` | insert the jobs of another plan at this point |

Leading and trailing blanks are ignored; fields are separated by one or more blanks or tabs.

## Includes

* `NAME` is relative to the directory of the plan that contains the `include`.
  `a/b.plan` including `c/d.plan` loads `a/c/d.plan`.
* `.` and `..` segments are resolved. A name may not climb above the plan root.
* A name starting with `/` is relative to the plan root.
* After resolution a plan name is at most 255 bytes.
* A plan may not include itself, directly or through other plans.
* **Includes may be nested 16 levels deep** below the root plan (the root is level 0, the
  deepest plan is level 16). This is a guarantee to integrators: sites organise their plans
  by equipment hierarchy and rely on it. A 17th level is an error.

## Limits

* At most 128 jobs in total. Job names are unique across all included plans.

## Where the loader runs

`schedd` loads the plan at start-up and again on every `SIGHUP`, on its reload worker
thread. That thread has a 128 KiB stack. Team rule for worker threads: the worst legal
input may use at most three quarters of the stack.
