# rp2350b-esp32c5-bsp

[![BSP CI](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-347D39)](LICENSE)
[![Scoop bucket](https://img.shields.io/badge/Scoop-lazyxi-4575B4)](https://github.com/Lazy-Xi/scoop-bucket)
[![Pico SDK 2.2.0](https://img.shields.io/badge/Pico_SDK-2.2.0-A22846)](https://github.com/Lazy-Xi/scoop-bucket/blob/main/bucket/pico-sdk.json)
[![ESP-IDF 6.1](https://img.shields.io/badge/ESP--IDF-6.1-E7352C)](docs/build.md)
[![Rust no_std](https://img.shields.io/badge/Rust-no__std-333333?logo=rust)](docs/languages.md)

面向 RP2350B 和 ESP32-C5 的 C、C++、Rust 三语言板级支持库。两端共用 C++23 协议与驱动，通过 C ABI 和 Rust `no_std` 封装提供能力协商、通信恢复、双向消息、异步事件与外设访问。RP 使用 Pico SDK，ESP 使用 ESP-IDF。

板间协议 v2 要求两端使用兼容的能力表。首次使用从[使用指南](docs/usage.md)开始，开发时可直接查阅 [API 参考](docs/api.md)。

## 文档导航

[在线 Wiki](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/wiki) · [首次上板](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/wiki/Quick-Start#首次上板) · [在线 API 参考](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/wiki/API)

下表链接到仓库内的文档，便于离线查阅和对照当前代码版本。

| 要完成的任务                               | 文档                                                                                               |
| ------------------------------------------ | -------------------------------------------------------------------------------------------------- |
| 从零构建、运行主机测试、观察第一次双板收发 | [使用指南](docs/usage.md) · [故障排查](docs/usage.md#故障排查)                                     |
| 查函数、参数、返回值和结构体               | [三语言 API 参考](docs/api.md) · [错误码](docs/api.md#返回值)                                      |
| 在现有应用中引入 BSP                       | [C、C++ 与 Rust 接入](docs/languages.md) · [构建与安装](docs/build.md)                             |
| 选择板型配置、核对引脚                     | [配置与接线](docs/hardware.md) · [能力协商](docs/api.md#能力协商)                                  |
| 实现 RP 主动发送、处理 ESP 事件            | [收发示例](docs/usage.md#收发消息) · [通信恢复与时序](docs/communication.md)                       |
| 接入外设或实现自定义驱动                   | [使用外设](docs/usage.md#使用外设) · [底层接口](docs/api.md#底层接口) · [协议设计](docs/design.md) |

## 快速开始

[Windows 安装依赖](#windows-安装依赖) · [macOS 安装依赖](#macos-安装依赖) · [构建与测试](#从项目根目录构建)

### Windows 安装依赖

推荐使用 Scoop 管理依赖，安装来源包括 `main`、`extras` 和自定义 bucket `lazyxi`。

在 PowerShell 中使用 [Lazy-Xi 的 Scoop bucket](https://github.com/Lazy-Xi/scoop-bucket)。已添加的 bucket 可跳过对应的 `bucket add`。运行主机测试需要 CMake 3.22+、Ninja 和支持 C11、C++23 的编译器，`build.ps1` 支持 Windows 自带的 Windows PowerShell 5.1 和 PowerShell 7。

```powershell
scoop install main/git
scoop bucket add extras
scoop bucket add lazyxi https://github.com/Lazy-Xi/scoop-bucket
scoop update
scoop install main/cmake main/ninja main/mingw
```

**RP2350B** 使用自定义 bucket 打包的 Pico SDK 2.2.0，已包含配套的 TinyUSB，并自动设置 `PICO_SDK_PATH`。如果尚无 Python 3，可用 `scoop install main/uv` 和 `uv python install 3.12` 安装。

```powershell
scoop install extras/gcc-arm-none-eabi lazyxi/pico-sdk
```

**ESP32-C5** 使用 EIM 管理 ESP-IDF。首次安装时运行以下命令。已有 v6.1 环境可跳过 `eim install`，用 `eim list` 确认版本。

```powershell
scoop install lazyxi/eim
eim install --idf-versions v6.1 --target esp32c5 --non-interactive true
eim list
```

在已激活 ESP-IDF 的终端构建，或让脚本从 `IDF_TOOLS_PATH` 下读取 `eim_idf.json`。若未设置该变量，可向 `build.ps1` 传入 `-EimConfig` 指定 EIM 配置文件。使用上述 bucket 按用户安装时，该文件位于 Scoop 根目录下的 `persist/eim/tools/eim_idf.json`。详见[构建配置](docs/build.md)。

**Rust 可选**。已有 Rust 工具链时跳过安装。两个目标分别用于 RP2350B 和 ESP32-C5。

```powershell
scoop install main/rustup
rustup default stable
rustup target add thumbv8m.main-none-eabi riscv32imac-unknown-none-elf
```

### macOS 安装依赖

在终端运行 `xcode-select --install` 安装 Apple 命令行工具，已安装可跳过。按 [Homebrew 官网](https://brew.sh/)安装 Homebrew 并完成终端环境配置，然后运行以下命令。

```sh
brew install cmake ninja
```

只做主机测试可直接执行下节的 `check`。构建固件时按目标安装依赖。

- **ESP32-C5** 首次安装按[ESP-IDF v6.1 与 RISC-V 工具链安装指南](docs/build.md#esp32-c5-与-esp-idf)执行。之后每次新开终端运行 `eim shell v6.1`，在新提示符下执行构建命令。
- **RP2350B** 按[Arm GNU、Pico SDK 2.2.0 与 TinyUSB 安装指南](docs/build.md#rp2350b-与-tinyusb)配置 `PICO_SDK_PATH`。
- **双端或 Rust 示例** 参见[双端构建与 Rust 工具链](docs/build.md#双端构建与-rust-示例)。

### 从项目根目录构建

先运行主机回环测试，无需连接开发板或安装两端 SDK。已安装 Rust 时可在配置命令后加 `-DRPESP_TEST_RUST=ON`，同时测试 Rust 封装与 C ABI 的互通。

```sh
cmake --preset default
cmake --build --preset check
```

准备好对应 SDK 后，选择要构建的目标。默认示例使用 C++，配置时传入 `-DRPESP_EXAMPLE_LANGUAGE=c` 或 `-DRPESP_EXAMPLE_LANGUAGE=rust` 可切换语言。

| 目标     | CMake（Windows 和 macOS）         | Windows PowerShell |
| -------- | --------------------------------- | ------------------ |
| 两端固件 | `cmake --build --preset firmware` | `.\build.ps1 all`  |
| RP2350B  | `cmake --build --preset rp2350`   | `.\build.ps1 rp`   |
| ESP32-C5 | `cmake --build --preset esp32c5`  | `.\build.ps1 c5`   |

只需要静态库时运行 `cmake --preset libraries` 和 `cmake --build --preset libraries`。构建不会自动烧录。RP 示例按 2 MiB 闪存布局，使用 SWD 下载 `build/rp/rpesp_rp2350b.elf`。C5 首次烧录请使用 `build/esp32c5/flash_args` 和完整产物，单独的应用镜像不包含引导程序和分区表。参见[使用指南](docs/usage.md)。

## RP 主动上报与板间事件轮询

两端都包含 `rpesp.hpp`。RP 持续运行 `rpesp::poll()`，调用 `rpesp::send_event(msg)` 即可主动上报。C5 调用 `rp::start_push(2000)` 启用 READY 上升沿唤醒，应用通过 `rpesp::next_event(msg)` 从本地队列读取。示例中 RP 每秒发送类型 3 的计数值，C5 的兜底采样间隔为 2 秒。RP 也支持将类型 1 的请求作为类型 2 的响应回传。类型编号由应用定义。事件传输不依赖任何外设开关，`link` 预设也可以使用。

[READY 唤醒](docs/communication.md#rp-主动上报) · [轮询流程、队列和确认规则](docs/communication.md#板间事件轮询) · [RP 示例](examples/rp/src/main.cpp) · [C5 示例](examples/c5/main/src/main.cpp)

写操作超时后，设备可能已执行命令。先核对设备状态，再决定是否重试。继电器和 PWM 的读回值只表示服务记录的最后一次成功写入。

## 接入已有项目

| 语言  | 入口                                                                                                              |
| ----- | ----------------------------------------------------------------------------------------------------------------- |
| C11   | [rpesp/bsp.h](shared/include/rpesp/bsp.h) 提供统一 C ABI                                                          |
| C++23 | 按目标包含 [RP2350B](rp2350/include/rpesp.hpp) 或 [ESP32-C5](esp32c5/rp_esp_bsp/include/rpesp.hpp) 的 `rpesp.hpp` |
| Rust  | [rpesp](rust/rpesp/src/lib.rs) 提供 `no_std` 封装，最终链接对应平台的 BSP 静态库                                  |

每个应用保存自己的配置头，例见 [project_config.hpp](examples/include/project_config.hpp)。从 `board`、`link`、`custom` 选一个基础预设，再覆盖任意字段。所有设置在编译时生效。两个目标要使用同一份配置，切换项目请使用各自的构建目录。

```cpp
#pragma once
constexpr cfg::Options rpesp_config(cfg::Options o) {
    o.rs485 = false;
    o.reuse_disabled_gpio = true;
    o.i2c_hz = 100000;
    return o;
}
```

这样 GP12、13、14 可通过 board::gpio_output 或 rp::gpio 使用。先断开 RS485 模块并检查排针复用。若只想自行管理引脚，保持 reuse_disabled_gpio=false，直接调用 SDK。若希望从空白配置开始，选择 link 并显式开启所需功能及 auto_init。

在应用的顶层 CMake 文件中，先设置以下变量，再引入组件。ESP-IDF 使用 CACHE 以传递到组件配置阶段，已有缓存可用 -D 参数覆盖。

```cmake
set(RPESP_ROOT "${CMAKE_CURRENT_LIST_DIR}/vendor/rp2350b-esp32c5-bsp")
set(RPESP_PROFILE board CACHE STRING "RPESP base")
set(RPESP_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/my_board.hpp" CACHE FILEPATH "App overrides")
```

RP2350B 工程在 `pico_sdk_init()` 后执行

```cmake
add_subdirectory("${RPESP_ROOT}" rp_esp_bsp-build)
target_link_libraries(my_app PRIVATE rpesp::bsp)
```

ESP32-C5 工程在引入 IDF 前执行 `list(APPEND EXTRA_COMPONENT_DIRS "${RPESP_ROOT}/esp32c5/rp_esp_bsp")`，应用组件使用 `idf_component_register(SRCS "main.cpp" PRIV_REQUIRES rp_esp_bsp)`。配置定义通过 PUBLIC 传到调用方。不要把两端 board.hpp 加进同一个目标。恢复默认用 `-DRPESP_CONFIG_FILE:FILEPATH= -DRPESP_PROFILE=board`。

### 从 ESP32-C5 读取 RP 端的 I²C 传感器

```cpp
#include "rpesp.hpp"

// Call after rpesp::init() succeeds on ESP32-C5. Replace 0x48 with the device address.
esp_err_t read_sensor(uint8_t (&data)[2]) {
    rp::Info info{};
    if (auto err = rp::probe(info); err != ESP_OK)
        return err;
    constexpr rpesp::I2cDevice sensor(rpesp::I2cBus::remote, 0x48);
    return sensor.read_register(0x01, data);
}
```

[I2cDevice](esp32c5/rp_esp_bsp/include/i2c_device.hpp) 的 `local` 使用 C5 本地总线，`remote` 通过 RP 的 I²C1。读寄存器使用重复起始，写单字节用 `write_register(reg, value)`，多字节地址或自定义帧用 `transfer(tx, rx)`。每次调用发起一次事务，不自动拆包或重试。频繁采样时可在建立连接时探测一次，通信恢复后再探测。

## 持续集成

[GitHub Actions 工作流](.github/workflows/ci.yml) 在分支推送、拉取请求和手动触发时执行以下检查。

- 对 `board`、`link`、`custom` 三种配置运行主机测试，覆盖协议恢复、模拟外设和跨语言回环。
- 检查 Rust 格式、Clippy、工作区测试及两个嵌入式目标的交叉编译。
- [校验文档](tests/check_docs.py)中的相对链接、章节锚点和 API 参考中的 C、Rust 函数签名。
- 分别用 Pico SDK 和 ESP-IDF 构建 C++ 示例并检查固件产物。实板接线与收发仍需按[使用指南](docs/usage.md)验证。

顶部徽章显示 `main` 分支的实时构建与测试状态。点击徽章可查看[运行记录和失败日志](https://github.com/Lazy-Xi/rp2350b-esp32c5-bsp/actions/workflows/ci.yml)。

## 许可证

本项目的原创代码、示例和文档采用 [MIT 许可证](LICENSE)。分发本项目的副本或实质性部分时，请保留版权声明和许可声明。

Pico SDK、TinyUSB、ESP-IDF 等第三方依赖各自遵循其原有许可证。分发包含这些组件的固件时，请一并核对所用版本的许可要求。
