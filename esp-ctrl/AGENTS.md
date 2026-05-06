# Repository Guidelines

## Project Structure & Module Organization
This repository follows the standard ESP-IDF layout. Keep application entry code in `main/`, reusable drivers or features in `components/<module>/`, and third-party dependencies in `managed_components/` when pulled from the ESP Component Registry. Treat `build/` as generated output only. Root files such as `CMakeLists.txt`, `sdkconfig`, and `sdkconfig.defaults` control project-wide build and configuration behavior.

## Build, Test, and Development Commands
Run all commands from the repository root after exporting the ESP-IDF environment.

- `idf.py set-target esp32`: select the chip target before the first build.
- `idf.py build`: configure and compile the firmware.
- `idf.py flash monitor`: flash the device and open the serial monitor.
- `idf.py menuconfig`: edit Kconfig options and persist them to `sdkconfig`.
- `idf.py fullclean`: remove generated artifacts when switching targets or fixing stale builds.

## Coding Style & Naming Conventions
Use 4-space indentation and keep braces, includes, and CMake structure consistent with surrounding files. Prefer clear module names such as `wifi_manager.c` and matching headers such as `wifi_manager.h`. Use `snake_case` for functions and variables, `UPPER_SNAKE_CASE` for macros and Kconfig symbols, and `ESP_LOGI/W/E` for runtime logging. Keep each component self-contained with its own `CMakeLists.txt` and public headers.

## Testing Guidelines
At minimum, every change must pass `idf.py build` for the active target. Add tests beside the component they cover, using ESP-IDF-friendly locations such as `components/<module>/test/` or a dedicated `test_apps/` directory when hardware setup is required. Name test files after the feature under test, for example `test_uart_bridge.c`. Include brief hardware validation notes in the PR when behavior depends on a board or peripheral.

## Commit & Pull Request Guidelines
Use short, imperative commit subjects and add a scope when helpful, for example `net: retry DHCP after reconnect`. Keep unrelated changes out of the same commit. PRs should explain the user-visible change, list the target board or chip, note any `sdkconfig` updates, and include build or flash evidence. Attach serial logs or screenshots when the change affects runtime behavior or provisioning flows.

## Security & Configuration Tips
Do not commit secrets, Wi-Fi credentials, or machine-specific serial settings. Prefer safe defaults in `sdkconfig.defaults`, and document any required environment variables or hardware assumptions in the PR.
