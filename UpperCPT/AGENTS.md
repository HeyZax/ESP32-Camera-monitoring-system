# Repository Guidelines

## Project Structure & Module Organization
This repository follows a standard ESP-IDF application layout. Keep application entry points in `main/`, reusable drivers or features in `components/`, and generated or fetched dependencies in `managed_components/`. Root-level build files such as `CMakeLists.txt`, `sdkconfig`, and `sdkconfig.defaults` define project-wide configuration. Treat `build/` as generated output and do not commit it.

Prefer small, focused components. For example, place camera-related code under `components/camera/` and keep public headers in each component's `include/` directory.

## Build, Test, and Development Commands
Use ESP-IDF tooling from the repository root:

- `idf.py set-target esp32`: set the chip target once for a new checkout.
- `idf.py build`: configure and compile the firmware.
- `idf.py flash monitor`: flash the device and open the serial monitor.
- `idf.py fullclean`: remove generated build artifacts before a clean rebuild.
- `idf.py menuconfig`: adjust project configuration interactively.

Run commands from the root so component discovery and `sdkconfig` handling stay consistent.

## Coding Style & Naming Conventions
Use 4-space indentation and keep lines readable rather than tightly packed. Follow ESP-IDF C/C++ conventions: `snake_case` for functions and variables, `UPPER_SNAKE_CASE` for macros and Kconfig symbols, and descriptive component names such as `camera_stream` or `net_client`.

Header files should expose only the public API for a component. Keep `static` helpers inside the corresponding `.c` or `.cpp` file.

## Testing Guidelines
At minimum, every change must still pass `idf.py build`. When adding automated tests, place them close to the code they validate, typically under a component-local test app such as `components/<name>/test_apps/`. Name tests after the behavior under test, for example `test_camera_init`.

Document any required hardware, pins, or peripherals in the PR when a change cannot be validated in simulation alone.

## Commit & Pull Request Guidelines
Use short, imperative commit subjects, ideally under 72 characters, such as `Add camera init retry logic`. Keep one logical change per commit when practical.

Pull requests should explain the change, affected board or target, configuration changes, and verification performed. Include logs or screenshots when serial output, UI, or image capture behavior changes.
