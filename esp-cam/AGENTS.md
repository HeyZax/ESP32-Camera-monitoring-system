# Repository Guidelines

## Project Structure & Module Organization
This repository follows the usual ESP-IDF application layout. Keep top-level build files such as `CMakeLists.txt`, `sdkconfig.defaults`, and `partitions.csv` at the root. Put board- or app-level startup code in `main/`. Reusable drivers and feature code belong in `components/`, with camera-related code under `components/camera/` and any new module in `components/<feature>/`. Keep public headers in each component's `include/` directory. Treat `build/`, `managed_components/`, and generated `sdkconfig` files as derived output unless a change is intentional.

## Build, Test, and Development Commands
Run commands from an ESP-IDF-enabled shell.

- `idf.py set-target esp32 build` configures the target and performs a full build.
- `idf.py menuconfig` updates Kconfig options before testing hardware changes.
- `idf.py -p COM3 flash monitor` flashes the board and opens the serial log.
- `idf.py fullclean` removes build artifacts when configuration changes get stuck.

Use the correct serial port and target for your board variant.

## Coding Style & Naming Conventions
Use 4-space indentation and keep C/C++ formatting consistent with existing ESP-IDF code. Prefer `snake_case` for files, functions, and variables, and keep macros and Kconfig symbols in `UPPER_CASE` such as `CONFIG_CAMERA_*`. Name components by responsibility, not by board model. Use `ESP_LOGI/W/E` instead of raw `printf` for runtime diagnostics, and return `esp_err_t` where failures need to propagate.

## Testing Guidelines
Every change should at least pass `idf.py build` for the affected target. For camera, networking, or PSRAM changes, run a hardware smoke test with `idf.py flash monitor` and verify boot, sensor init, and one end-to-end capture or stream path. Add focused regression coverage near the modified component when you introduce new logic.

## Commit & Pull Request Guidelines
Keep commit subjects short, imperative, and scoped when helpful, for example `camera: fix frame buffer release` or `build: update sdkconfig defaults`. Avoid mixing refactors, config churn, and functional changes in one commit. PRs should explain the target board, summarize behavior changes, list config or partition updates, and include serial logs or screenshots when the change affects device output or a web UI. Link the related issue when one exists.

## Configuration & Safety Notes
Prefer editing `sdkconfig.defaults` over committing local `sdkconfig` noise. Document any pin-map, PSRAM, or sensor timing changes in the PR so others can reproduce the setup safely.
