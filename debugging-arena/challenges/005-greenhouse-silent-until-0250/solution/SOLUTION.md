# Solution - The greenhouse controller that dies at ten to three

Output below was captured on Linux x86-64 with gcc 13 and gdb at `-O0 -g`. Addresses differ
between machines.

## 1. The crash

```console
$ gdb --args build/greenctl data/plan.conf data/night-2026-12-18.csv
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
0x000000f000000032 in ?? ()
(gdb) bt
#0  0x000000f000000032 in ?? ()
#1  0x0000555555555c86 in control_set (out=0x5555555590e0 <registry+128>, on=1) at src/control.c:9
#2  0x0000555555555eb7 in control_step (plan=0x555555559100 <plan>) at src/control.c:55
#3  0x000055555555614a in main (argc=3, argv=...) at src/main.c:42
(gdb) frame 1
9	        out->drive(out, on);
(gdb) print *out
$1 = {name = 0x555555557085 "siren", drive = 0xf000000032, pin = 12, on = 1, switches = 1}
(gdb) x/2dw &out->drive
0x5555555590e8 <registry.1+136>:	50	240
```

The siren's driver pointer is two ordinary decimal numbers: 50 and 240. They are the
`alarm_below=50` and `max_on=240` of the first line of the plan. The crash is at 02:50
because that is the first time anything asked for the siren (the frost bell, 4.9 degrees).
The code and the rule that were running at the time are innocent.

## 2. Catch the write

```console
(gdb) break main.c:22
(gdb) run
(gdb) watch -l registry.outputs[3].drive
(gdb) continue
Old value = (void (*)(output_t *, int)) 0x5555555553ba <siren_drive>
New value = (void (*)(output_t *, int)) 0x555500000032
(gdb) bt
#0  parse_number (text=... "50", limit=600, out=0x5555555590e8 <registry+136>) at src/plan.c:21
#1  0x000055555555585d in parse_options (reg=..., rule=0x5555555590e0 <registry+128>) at src/plan.c:48
#2  0x0000555555555a08 in plan_add_line (..., line=... "rule sensor=bench_temp output=bench_heater on=80 off=100 alarm=siren alarm_below=50 max_on=240\n") at src/plan.c:82
(gdb) continue
New value = (void (*)(output_t *, int)) 0xf000000032
#0  parse_number (text=... "240", ...) at src/plan.c:21
```

Frame 1 is the giveaway: `rule` is `registry+128`, which is `&registry.outputs[3]`, the
siren. A rule lives in a local variable of `plan_add_line`, never inside the device table.
Something replaced the value of `rule` while the line was being parsed: the option handled
just before `alarm_below`, which is `alarm`:

```c
rc = registry_resolve(reg, REG_OUTPUT, value, &rule);
```

## 3. Root cause

`registry_resolve` stores an `output_t *` at the address it is given. The address must be that
of an `output_t *` variable, `&rule->alarm`. `&rule` is the address of the `rule_t *`
parameter, so the call redirects `rule` to the siren object. From there on:

- `rule->alarm` of the real rule is never set;
- every later option on the line is written into the output object. `alarm_below` (offset 8 in
  `rule_t`) and `max_on` (offset 12) land on the low and high half of `output_t.drive`
  (offset 8).

The type system would normally refuse this: `rule_t **` is not `output_t **`. The parameter is
`void *`, which accepts any object pointer without a diagnostic. No bounds are exceeded, so
this is type confusion, not overflow.

## 4. Did November's plan work?

No. It did not crash, because `alarm=` was the last option on each line and nothing was
written through the redirected pointer. But `rule->alarm` was NULL for every rule: **no
threshold alarm ever worked**. The siren heard in `make run-ok` is the frost bell, which is an
ordinary `output=siren` rule. Tidying the file turned a silent failure into a loud one. After
the fix, run November's plan again and check the alarms it was always supposed to raise.

## 5. Fix

`solution/src/plan.c` passes `&rule->alarm`.

Reordering the plan file, or checking `drive` for NULL, fixes nothing. Parsing `alarm` last is
also insufficient: the alarm is still lost, and the tests check that it is stored.

A better interface removes the `void *`:

```c
sensor_t *registry_sensor(registry_t *reg, const char *name);   /* NULL if unknown */
output_t *registry_output(registry_t *reg, const char *name);
```

`rule->alarm = registry_output(reg, value);` lets the compiler check the types.
(`include/registry.h` is read-only here; in your own code, change it.)

## Prevention

- Coding rule: no `void *` output parameters where the set of types is small. Return the
  pointer, or give one function per type.
- Review question for any `void *` or `T **` parameter: "what is the static type of the
  argument, and is it what the callee writes?" Say it out loud for each call.
- `const` helps: a parameter declared `rule_t *const rule` still allows `&rule` to convert to
  `void *`, but only with a `-Wdiscarded-qualifiers` warning (GCC and clang both report it),
  which `-Werror` turns into a build failure.
- Test: for every optional setting, assert that it was stored, not only that the line was
  accepted; try the options in more than one order.
- Design: keep function pointers in `static const` tables and store an index or a pointer to
  the table entry in the mutable object, so that a stray write cannot become a jump.
