# MSPM0G3507_TEMPLATE

MSPM0G3507 空工程模板：ARM GCC + CMake + Ninja + TI DriverLib + 逐飞库（zf）+ J-Link 烧录。

## 快速开始

1. 复制整个目录并改名，例如 `MSPM0G3507_MYPROJECT`。
2. 不要带上旧的 `build/`（复制后删掉即可，`Configure` 会重新生成）。
3. 用 VS Code 打开新目录，运行任务：`Configure` → `Build` → `Flash`。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `CMakeLists.txt` / `CMakePresets.json` | 构建入口，`debug-armgcc` / `build-debug` 预设 |
| `ti_msp_dl_config.c/h` | SysConfig 生成代码（80 MHz、HFXT 40 MHz、`LED_0` = PB22） |
| `empty.syscfg` | SysConfig 工程文件，任务 `SysConfig` 会打开根目录首个 `.syscfg` |
| `linker/` | 链接脚本、OpenOCD 配置、SVD |
| `include/` | CMSIS、TI DriverLib、逐飞库头文件 |
| `source/` | 启动文件、DriverLib 源码、逐飞库源码 |
| `user/` | **业务代码放这里**，`CMakeLists.txt` 递归收集 `user/*.c` |
| `.vscode/` | 任务、调试配置、烧录脚本 |

## 工具链

`.env` 是 CMake Tools 读取的环境变量，换机器时按实际安装路径修改后再打开工程。

## 烧录与调试

| 任务 | 作用 |
| --- | --- |
| `Flash` | 先 Build，再烧录 `build/MSPM0.hex` 并运行 |
| `Flash (Probe)` | 只连接目标、不烧录，用于排查 SWD/DAP |
| `Erase Chip` | 整片擦除，用于清掉锁死 SWD 的旧固件 |

烧录默认使用 `C:/Program Files/SEGGER/JLink_V966/JLink.exe`，换 J-Link 版本时改
`.vscode/tasks.json` 与 `.vscode/scripts/flash.cmd` 里的路径。调试可用
`Debug (Cortex-Debug J-Link)`。

## 编译开关

`CMakePresets.json` 中：

- `USE_ZF_LIB`：逐飞库，默认 `ON`
- `USE_TI_DRIVERS`：TI Drivers，默认 `OFF`
- `USE_FREERTOS`：FreeRTOS，默认 `OFF`
