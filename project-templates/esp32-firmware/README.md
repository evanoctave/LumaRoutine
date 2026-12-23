# Template: esp32-firmware

An ESP-IDF project whose application logic is a component that also compiles on your computer,
so that most mistakes are found by a unit test instead of by flashing and watching a serial port.

```sh
python3 scripts/render_template.py esp32-firmware "My Sensor Node" --dir ~/code/my-sensor-node
```

Variables: `project_name`, `description`, `author` (`project_slug` and `year` are derived).

## What you get

`main/` (glue), `components/app_logic/` (one tested function: a wrap-safe heartbeat),
`host_test/` (plain CMake and CTest), `sdkconfig.defaults`, `partitions.csv`, debugger files,
format and static-analysis configuration, a container for host tools, CI and release workflows,
licence and project documents. There are no drivers: writing them is the point of the project.

## Choices worth knowing

- **Host tests are a separate CMake project.** ESP-IDF owns the top-level `CMakeLists.txt`.
- **Time is an argument.** The logic never reads a clock, so a test can place it just before the
  32-bit millisecond counter wraps.
- **No LED pin.** The heartbeat is logged; the pin depends on the board, so read its schematic
  before adding one.
- **Target `esp32`.** For another chip change `CONFIG_IDF_TARGET`, and check `debug/esp32.gdb`,
  which is specific to the original ESP32.

## Verification

2026-12-23, Ubuntu 24.04 x86-64. GCC 13.3.0, Clang 18.1.3, CMake 3.28.3, clang-format and
clang-tidy 18.1.3, Cppcheck 2.13.0, arm-none-eabi-gcc 13.2.1.

| Command or check | Result |
|---|---|
| `python3 scripts/render_template.py --verify esp32-firmware` | PASS |
| Generated as "Other Name"; search for leftover placeholders and `demo-project` | none |
| Host tests with GCC and Clang (Release), Clang with ASan and UBSan | 1/1 passed each |
| `clang-format --dry-run --Werror` on all C files; `clang-tidy` and Cppcheck on the host sources | no findings |
| `app_logic.c` compiled for Cortex-M4 with `-Wall -Wextra -Werror` (a 32-bit `long` `uint32_t` check, not an ESP32 build) | compiled |
| `main/main.c` compiled against hand-written stand-in headers | compiled without warnings |
| Workflow YAML parsed; `launch.json` parsed with comments removed | ok |

## Not verified

- **`idf.py build` was not run**: ESP-IDF is not installed here. The stand-in headers prove only
  that `main.c` is valid C, not that names and signatures match your ESP-IDF version.
- `sdkconfig.defaults`, `partitions.csv` and the component `CMakeLists.txt` files were never
  processed by ESP-IDF.
- Nothing was flashed or run on hardware. `debug/esp32.gdb` and JTAG were not tried.
- The GitHub Actions workflows never ran. The `espressif/idf:release-v5.3` image was not pulled;
  check the tag on Docker Hub.
- `Dockerfile.dev` was not built. `.vscode/launch.json` was not opened in VS Code.
- macOS was not tried.
