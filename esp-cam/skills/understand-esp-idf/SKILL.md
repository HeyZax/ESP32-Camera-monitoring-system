---
name: understand-esp-idf
description: Understand ESP-IDF source code, drivers, components, and API usage. Use when Codex needs to explain an ESP-IDF function, macro, type, Kconfig option, or component; trace a call chain or initialization flow; find declaration, definition, or example locations; summarize typical usage for APIs such as esp_camera_init or nvs_flash_init; or handle requests like "查找 xxx 的典型用法", "分析 xxx 做了什么", and "定位 xxx 的定义或调用链".
---

# Understand ESP-IDF

## Overview

从当前工程、`IDF_PATH`、头文件、实现文件和官方示例中收集一手证据，再回答 ESP-IDF 的源码理解和 API 用法问题。优先给出带文件定位的结论，不依赖二手资料。

## Choose the workflow

- 遇到“做了什么”“调用链是什么”“为什么这样初始化”“哪些配置项会影响行为”，先读 [references/source-tracing.md](references/source-tracing.md)。
- 遇到“怎么用”“典型示例在哪”“要包含哪个头文件”“初始化顺序是什么”，先读 [references/api-usage.md](references/api-usage.md)。
- 问题同时涉及实现和用法时，同时读取两份参考文档；先说明外部调用方式，再展开内部实现链路。

## Search order

1. 先查当前工程的 `main/`、`components/`、`managed_components/`、`CMakeLists.txt`、`sdkconfig`、分区表和项目文档。
2. 如果环境里存在 `IDF_PATH`，再查 `$IDF_PATH/components/`、`$IDF_PATH/examples/`，必要时补查 `$IDF_PATH/docs/`。
3. 排除 `build/`、`cmake-build-*` 等生成目录，避免把生成代码或缓存结果当成真实实现。
4. 遇到 `esp_camera_*` 之类的相机 API，优先查 `managed_components/espressif__esp32-camera/` 或项目自带 camera 组件，再确认是否需要继续追到 ESP-IDF 主树。

## Evidence priority

- 先看 `include/*.h`，确认声明、注释、结构体、宏和返回值。
- 再看 `src/*.c`、`*.cpp`，确认真实实现、内部 helper、状态变化和错误路径。
- 再看 `examples/**/main/*`，提炼典型用法和最小调用顺序。
- 同时检查 `Kconfig`、`sdkconfig`、`idf_component.yml`、`CMakeLists.txt`、分区表，确认依赖和开关。
- 只有在没有正式示例或需要确认边界行为时，才把 `test/` 或 `test_apps/` 当作补充证据。

## Output requirements

- 始终给出声明位置、实现位置，以及至少一个调用点或示例位置。
- 把“源码已确认的事实”和“基于上下文的推断”分开表达。
- 说明必要头文件、关键配置结构、初始化与释放配对、常见错误处理。
- 用户明确要求“典型用法”时，优先总结调用顺序、参数准备和示例来源，不要先陷入完整内部调用链。
