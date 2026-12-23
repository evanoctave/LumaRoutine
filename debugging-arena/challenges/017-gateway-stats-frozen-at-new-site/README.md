---
id: dbg-017-gateway-stats-frozen-at-new-site-readme
title: "Same channels, new site, and most of the statistics stay at zero"
type: challenge
domain: debugging
tags: [c, telemetry, gateway, heap, asan, valgrind, gdb]
difficulty: 2
updated: 2026-12-23
---

# Same channels, new site, and most of the statistics stay at zero

## Scenario

`gatewayd` collects samples from field nodes on a boiler-house bus and keeps running
statistics per measurement *channel* (boiler outlet temperature, drum level, …). A site
configuration defines the channels and *routes* every field source (node + sensor) to one of
them. The part you have here is the gateway core (`src/gateway.c`, `src/chan_registry.c`)
plus `gwstats`, a tool that replays a captured bus trace through the core and prints the
statistics table. Field engineers use it to check a configuration before it goes on site.

Bug report from commissioning, site B:

> The reference plant has run the factory configuration for two years without a problem.
> For site B we now generate the configuration from the asset list with `provision.py`. It
> defines **the same ten channels and the same ten routes** as the factory file — I diffed the
> sorted statements, they are identical. With the generated file the gateway starts, accepts
> every sample (the "without a route" counter stays at 0), and then reports zero samples for
> eight of the ten channels. The last two channels are fine. No error, no crash on my
> machine. Sorting the generated file by hand "fixes" it, but nobody here can say why, and I
> am not shipping a workaround I do not understand. One of the integrators says he once saw
> the daemon die with a glibc "corrupted" message after a hot reconfiguration; I could not
> reproduce that.

## What you observe

```console
$ make run
build/gwstats data/factory.conf data/capture.txt
loaded data/factory.conf
replayed capture: 300 sample(s) accepted
channel         unit    samples        last         min         max        mean
boiler_in       degC         30      63.235      60.501      63.496      62.106
boiler_out      degC         30      89.845      86.001      89.995      88.304
flue_gas        degC         30     192.043     185.004     196.968     191.560
feed_press      bar          30      12.253      12.200      12.599      12.389
steam_press     bar          30       9.655       9.650       9.949       9.777
drum_level      mm           30     306.267     298.000     321.935     308.684
o2_stack        pct          30       3.589       3.100       3.698       3.409
fuel_flow       kg_h         30     156.943     139.000     156.951     149.281
air_flow        kg_h         30    2236.527    2150.001    2269.618    2217.411
stack_temp      degC         30     139.936     138.000     145.975     141.964
10 channel(s), 10 route(s), 0 sample(s) without a route

build/gwstats data/site_b.conf data/capture.txt
loaded data/site_b.conf
replayed capture: 300 sample(s) accepted
channel         unit    samples        last         min         max        mean
boiler_in       degC          0           -           -           -           -
boiler_out      degC          0           -           -           -           -
flue_gas        degC          0           -           -           -           -
feed_press      bar           0           -           -           -           -
steam_press     bar           0           -           -           -           -
drum_level      mm            0           -           -           -           -
o2_stack        pct           0           -           -           -           -
fuel_flow       kg_h          0           -           -           -           -
air_flow        kg_h         30    2236.527    2150.001    2269.618    2217.411
stack_temp      degC         30     139.936     138.000     145.975     141.964
10 channel(s), 10 route(s), 0 sample(s) without a route
```

That is the output on Linux x86-64 with glibc 2.39 (gcc 13). 300 samples are accepted in both
runs; in the second run 240 of them leave no trace. What exactly is printed for the first
eight channels is not guaranteed on another C library — if your machine prints something
else, or crashes, that is the same defect.

`make test` builds the unit tests with AddressSanitizer and stops in the fourth test:

```console
$ make test
ASAN_OPTIONS=detect_leaks=0 build/test_gateway
run  errors
ok   errors
run  channels_then_routes
ok   channels_then_routes
run  channel_route_pairs_small
ok   channel_route_pairs_small
run  channel_route_pairs_site
=================================================================
==6004==ERROR: AddressSanitizer: ...
```

(The report is about sixty lines long. Read all of it: it has three stack traces and each one
answers a different question.)

## Your task

1. Find out why the *order* of the statements in the configuration decides whether a channel
   gets its samples, and why exactly the first eight channels are affected.
2. Explain where the 240 "accepted" samples went.
3. Fix the defect in the gateway core so that `make test` exits with status 0. Editing the
   configuration files is not a fix: the grammar in `include/gateway.h` allows statements in
   any order as long as a channel is defined before it is routed.
4. Write down which rule a user of `chan_registry.h` has to know that the header does not
   tell them.

## Rules

* You may edit: `src/gateway.c`, `src/chan_registry.c`, `include/chan_registry.h`.
* Do not edit `tests/`, `Makefile`, `include/gateway.h`, `src/main.c` or the files in `data/`.
  The tests use only the functions declared in `gateway.h`; everything behind that interface
  is yours to reshape.
* The registry must keep growing on demand: no fixed upper limit on the number of channels
  (one test defines 300).
* No new warnings: `-std=c11 -Wall -Wextra -Wpedantic -Werror`.
* Open `hints.md` only after you have read a complete sanitizer report from top to bottom.

## How to run

```bash
make             # build build/gwstats (no sanitizer: the way it runs on site)
make run         # reproduce the report: factory config, then site B config
make test        # unit tests under ASan + UBSan; exit status 0 only when the defect is fixed
make SAN=1 run   # the replay tool itself under the sanitizers
make clean
```

Requires a C11 compiler with AddressSanitizer support (gcc or clang; Apple clang is fine) and
make. Linux and macOS. `valgrind build/gwstats data/site_b.conf data/capture.txt` is an
alternative on Linux.

## What you will practise

* Reading an AddressSanitizer (or Valgrind) report completely: the access, the free, the
  allocation — and turning the three stacks into a timeline.
* Using `gdb` to compare addresses held in one data structure with the storage owned by
  another.
* The ownership and lifetime rules of memory that `realloc` manages.
* Choosing a stable handle (pointer, index, id) for objects stored in a container that grows.
