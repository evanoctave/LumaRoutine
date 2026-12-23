# Template: iot-device

A Wi-Fi and MQTT telemetry skeleton for ESP-IDF. The parts that decide things (sampling
schedule, reconnect backoff, connection state, message format) are portable C with host tests; a
simulator sends the same messages to a mosquitto broker on 127.0.0.1.

```sh
python3 scripts/render_template.py iot-device "Greenhouse Node" --dir ~/code/greenhouse-node
```

Variables: `project_name`, `description`, `author` (`project_slug` and `year` are derived).

## What you get

`main/` (Wi-Fi, MQTT, Kconfig menu with placeholder settings), `components/device_logic/`,
`host_test/`, `host_sim/` (simulator and broker integration test), flash layout, debugger files,
format and static-analysis configuration, containers, CI and source-only release workflows.
No credentials are in the template; you enter yours with `idf.py menuconfig`.

It is not a product: TLS, updates, buffering and provisioning are yours to design.

## Choices worth knowing

- **One owner for state.** Event handlers only post to a queue, so the state machine needs no lock
  and a host test can replay any event order.
- **Wi-Fi and broker status are separate flags**, because a short Wi-Fi drop may go unnoticed by
  the MQTT client. A test covers that order of events.
- **The simulator pipes into `mosquitto_pub`** and does not implement MQTT.
- **The integration test is optional**: CTest reports it as skipped without mosquitto. It picks a
  random high port and retries, because mosquitto cannot report an ephemeral one back.

## Verification

2026-12-23, Ubuntu 24.04 x86-64. GCC 13.3.0, Clang 18.1.3, CMake 3.28.3, clang-format and
clang-tidy 18.1.3, Cppcheck 2.13.0, mosquitto 2.0.18, ShellCheck 0.9.0, arm-none-eabi-gcc 13.2.1.

| Command or check | Result |
|---|---|
| `python3 scripts/render_template.py --verify iot-device` | PASS |
| Generated as "Other Name"; search for leftover placeholders and `demo-project` | none |
| `ctest` with GCC, Clang, and Clang with ASan and UBSan | 2/2 passed each, broker test ran |
| `integration_test.sh` with mosquitto hidden from `PATH` | exit 77 (skip) |
| `device_sim --dry-run`; invalid device id; no broker listening | payloads printed; exit 2; exit 1 |
| `clang-format --dry-run --Werror`, `clang-tidy` and Cppcheck on the host sources; ShellCheck on the script | no findings |
| `device_logic.c` compiled for Cortex-M4 with `-Wall -Wextra -Werror` (32-bit `long` check, not an ESP32 build) | compiled |
| `main/main.c` compiled against hand-written stand-in headers | compiled without warnings |
| Workflow YAML parsed; `launch.json` parsed with comments removed | ok |

## Not verified

- **`idf.py build` was not run**: ESP-IDF is not installed here. The Wi-Fi, event, NVS and MQTT
  calls follow the v5.x API as remembered by the author; the stand-in headers were written from
  the same memory and cannot catch a wrong name or signature. Expect to fix compile errors, and
  check the ESP-IDF API reference for your version. Newer major versions may ship the MQTT
  client as a separate component (unverified).
- `Kconfig.projbuild`, `sdkconfig.defaults`, `partitions.csv` and the component build files were
  never processed by ESP-IDF, and whether the image fits its partition is unknown.
- Nothing was flashed or run on hardware; no Wi-Fi connection was ever made.
- The GitHub Actions workflows never ran. The `espressif/idf:release-v5.3` image was not pulled.
- `Dockerfile.dev` was not built, the gdb file was not used, VS Code was not opened.
- macOS was not tried.
