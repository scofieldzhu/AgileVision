# 持续集成（CI）

> 目标：用**同一个入口**跑本地与远端流水线，避免"本地这么跑、CI 那么跑"的漂移。
> 入口脚本：[`tools/ci/run_ci.ps1`](../../tools/ci/run_ci.ps1)；远端编排：[`.github/workflows/ci.yml`](../../.github/workflows/ci.yml)。

## 1. 流水线做什么

| 步骤 | 命令 | 说明 |
| --- | --- | --- |
| 配置 | `cmake -S . -B build/ci -G "Visual Studio 17 2022" -A x64 -DAGV_BUILD_TESTS=ON` | 提供 `-VcpkgRoot` 时追加 toolchain 与 `x64-windows` triplet |
| 构建 | `cmake --build build/ci --config <Config> --parallel` | 默认 Release、Debug 各一遍 |
| 测试 | `ctest --test-dir build/ci -C <Config> --output-on-failure` | 冒烟测试内置 120s 超时，死锁回归会转成失败 |
| 规范门禁 | `python tools/style_check.py source/agile_vision` | 必须 0 违规 |
| 安装（可选） | `cmake --install build/ci --config Release` | 校验安装规则；Windows build 任务会执行，并随后用 `tools/ci/test_install_consumer.ps1` 验证独立消费者 |

## 2. 本地用法

```powershell
# 标准双配置（含规范检查、安装）
powershell -NoProfile -ExecutionPolicy Bypass -File tools/ci/run_ci.ps1 -VcpkgRoot E:/Code/vcpkg

# 只跑 Release、跳过安装
powershell -NoProfile -ExecutionPolicy Bypass -File tools/ci/run_ci.ps1 -Configs Release -VcpkgRoot E:/Code/vcpkg -SkipInstall

# 指定 Python（本机 python 不在 PATH 或只有 Store 占位别名时）
... -Python C:/path/to/python.exe
```

参数：

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `-Configs` | `Release, Debug` | 要构建/测试的配置列表 |
| `-BuildDir` | `build/ci` | 构建目录 |
| `-VcpkgRoot` | `$env:VCPKG_ROOT` | vcpkg 根目录；未提供则依赖 CMAKE_PREFIX_PATH 等既有配置 |
| `-Python` | 自动探测 | Python 3 可执行文件 |
| `-SkipStyle` | 关 | 跳过规范门禁 |
| `-SkipInstall` | 关 | 跳过安装步骤 |
| `-Clean` | 关 | 先删除构建目录 |
| `-EnableAsan` | 关 | 配置时加 `-DAGV_ENABLE_ASAN=ON`（MSVC ASan） |
| `-Targets` | 空 | 只构建指定目标（如 `agv_basic_test`） |
| `-TestFilter` | 空 | 只运行匹配的 CTest 用例（`ctest -R`） |

## 3. GitHub Actions

`.github/workflows/ci.yml` 的任务：

- **build**（矩阵 `Release` / `Debug`）：checkout → 缓存/安装 vcpkg `spdlog:x64-windows` → 调用 `run_ci.ps1`（不带 `-SkipInstall`，安装后）→ `test_install_consumer.ps1` 验证安装包。
- **asan**：把 MSVC 的 `clang_rt.asan_dynamic-x86_64.dll` 所在目录加入 `PATH`，先用 AddressSanitizer 跑 `agv_basic_test`，再以同一 `build/asan` 配置构建并跑 `agv_smoke_test`（引擎/引脚/插件用例）。
- **style**：`actions/setup-python` + `tools/style_check.py`，失败即红。
- **linux**：Ubuntu + apt 的 cmake/ninja/g++/libspdlog-dev，`AGV_BUILD_STUDIO=OFF`、`AGV_BUILD_TOOLBOX=OFF`、`AGV_BUILD_TESTS=ON` 构建并跑两套核心测试；根 CMake 为 `agv_build_config` 链接 `Threads::Threads` 与 `CMAKE_DL_LIBS`（UNIX），`smoke_test/CMakeLists.txt` 在 toolbox 关闭时跳过 `agv_toolbox_test` 目标。
- **tsan**：Ubuntu 同依赖，GCC `-fsanitize=thread` 配置/链接（`AGV_BUILD_STUDIO/OFF + TOOLBOX/OFF`），启用 `TSAN_OPTIONS=halt_on_error=1` 运行核心测试。Linux/TSan 任务为新增，首次远端结果待验证。

触发条件：`push` 到 `main`、所有 `pull_request`、手动 `workflow_dispatch`。

## 4. 常见问题

| 现象 | 原因 / 处理 |
| --- | --- |
| `pwsh 不是内部或外部命令` | 本机只有 Windows PowerShell 5.1；用 `powershell -File` 调用，脚本本身兼容 5.1 |
| `Step failed: Style check (exit 9009)` | `python` 解析到 Store 占位别名；安装 Python 3 或用 `-Python` 指定真实解释器 |
| `MSB6001` / 代理相关报错 | 环境里 `HTTPS_PROXY` 与 `https_proxy` 重复；执行前清掉一类 |
| 配置阶段找不到 spdlog | 未提供 `-VcpkgRoot` 且机器上没有 spdlog；安装 `vcpkg install spdlog:x64-windows` |
| 测试超时 | 用例内置 120s 上限；优先查死锁/线程池饥饿，不要盲目调大 |
| ASan 测试报找不到 DLL | 把 MSVC 的 `clang_rt.asan_dynamic-x86_64.dll` 所在目录加入 `PATH`（CI 的 asan 任务已自动处理） |

## 5. 后续可扩展

- 缓存 `build/ci` 的对象文件（当前只缓存 vcpkg）；
- 增加 `-Generator Ninja` 变体（单配置构建更快）；
- 把 `ctest` 的 JUnit 输出接入报告的插件；
- 需要发布产物时，再为 `install` 步骤加 `upload-artifact`。
