---
id: dbg-018-hub-config-keys-under-wrong-section-readme
title: "The daemon that ignores every section of its configuration"
type: challenge
domain: debugging
tags: [cpp, cpp20, parser, configuration, gdb, watchpoint, sanitizers]
difficulty: 3
updated: 2026-12-23
---

# The daemon that ignores every section of its configuration

## Scenario

`sensorhubd` reads temperature and humidity sensors in server racks and publishes them over
MQTT. Its configuration is an INI-style file; `src/config.cpp` is the reader and
`hubconf-check` is the tool operators run to see what the daemon will make of a file.

Bug report, filed against release 3.1:

> After upgrading the rack 3 hub from 3.0 to 3.1 the daemon starts without any error and then
> tries to connect to `localhost:1883`. Our file says `broker.example.com:8883`. The polling
> interval, the I2C addresses and the alert threshold are ignored as well — everything
> behaves as if the file were almost empty. `log_level` **is** honoured: we get `info` logs,
> the default would be `warning`. Rolling back to 3.0 with the same file works.
>
> The only change to the reader between 3.0 and 3.1 is the performance work for the fleet
> configurations ("parse 40 000 lines without allocating per line"), which was reviewed and
> has unit tests. Those tests still pass on the release branch. CI also runs them under
> AddressSanitizer and UBSan: clean.

A note from the developer who took the first look:

> `hubconf-check` shows the values and the line numbers are right, so the tokenizer is fine.
> The section names are not. I do not understand the pattern, and neither sanitizer says a
> word. Handing over — I am on call this week.

## What you observe

```console
$ make run
build/hubconf-check data/sensorhub.conf
stored assignments:
  line  4  [global] log_level = info
  line  5  [global] pid_file = /run/sensorhubd.pid
  line  8  [ost ] host = broker.example.com
  line  9  [ort ] port = 8883
  line 10  [lien] client_id = hub-rack3
  line 11  [eepa] keepalive = 30
  line 14  [us      = i2c-] bus = i2c-1
  line 15  [ddress  = 0x76] address = 0x76
  line 16  [nterval = 5\x0076] interval = 5
  line 19  [us      = i2c] bus = i2c-1
  line 20  [ddress  = 0x4] address = 0x45
  line 21  [nterval = 10\x00] interval = 10
  line 24  [emp_hi] temp_high = 35.5
  line 25  [essage] message = Rack 3 #overheat; check CRAC unit

effective settings:
  global.log_level           = info                        (file)
  mqtt.host                  = localhost                   (DEFAULT)
  mqtt.port                  = 1883                        (DEFAULT)
  mqtt.client_id             = sensorhub                   (DEFAULT)
  mqtt.keepalive             = 60                          (DEFAULT)
  sensors.bme280.bus         = i2c-0                       (DEFAULT)
  sensors.bme280.address     = 0x77                        (DEFAULT)
  sensors.bme280.interval    = 60                          (DEFAULT)
  sensors.sht31.address      = 0x44                        (DEFAULT)
  alerts.temp_high           = 40.0                        (DEFAULT)
  alerts.message             = over temperature            (DEFAULT)
1 of 11 settings taken from the file
```

(`hubconf-check` prints non-printable bytes as `\xNN`.) Identical output with g++ 13
(libstdc++) and clang++ 18 on Linux x86-64.

```console
$ make test
...
run  rack_file
  FAIL tests/test_config.cpp:107: [mqtt] host: expected "broker.example.com", got nothing
  FAIL tests/test_config.cpp:108: [mqtt] port: expected "8883", got nothing
...
86 checks, 61 failed
make: *** [Makefile:36: test] Error 1
$ make clean && make SAN=1 test       # same failures, and not one sanitizer report
```

## Your task

1. Explain the pattern. Why is the section of line 8 `ost `, why does line 16 contain a zero
   byte followed by `76`, and why are the two `global` keys correct?
2. Explain why AddressSanitizer and UBSan have nothing to say about this file — and construct
   a small input for which ASan *does* report something (optional, but instructive).
3. Fix the reader so that `make test` exits with status 0, without giving up the property the
   3.1 change was made for: no per-line allocation for lines that do not store anything.
4. State, in one sentence, the rule for using `std::string_view` that the 3.1 change broke.

## Rules

* You may edit: `src/config.cpp` and `include/hubconf/config.hpp`.
* Do not edit `tests/`, `Makefile`, `src/main.cpp` or `data/`. The tests use only the public
  interface declared in `config.hpp`; keep those signatures and their documented behaviour.
* No new warnings: `-std=c++20 -Wall -Wextra -Wpedantic -Werror`, with g++ and clang++.
* Do not open `hints.md` before you have used a debugger on this at least once.

## How to run

```bash
make                  # build build/hubconf-check
make run              # reproduce the symptom on data/sensorhub.conf
make test             # unit tests; exit status 0 only when the defect is fixed
make SAN=1 test       # the same under AddressSanitizer + UBSan
make CXX=clang++ test
make clean
```

Requires a C++20 compiler (g++ 11 or newer, clang++ 14 or newer, Apple clang 14 or newer) and
make. Linux and macOS.

## What you will practise

* Reasoning from a *pattern* in corrupted output back to the memory that produced it.
* gdb on C++: breaking in a member function, printing `std::string` / `std::string_view`,
  comparing `data()` addresses, and using a hardware watchpoint (`watch -l`) to catch the
  statement that changes a byte.
* What `std::string_view` does and does not own, and what invalidates it.
* Understanding what a sanitizer checks — and therefore what it cannot see.
