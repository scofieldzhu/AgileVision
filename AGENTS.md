# AGENT.md — AgileVision 智能体协作指南

> 本文件是 AI 编码助手（以及新成员）在本仓库开展工作的**入口约定**：先读它，再按指引定位到权威文档与源码。
>  本文所有结论以当前源码为准；未实现或存疑之处见 [`docs/06-reference/known-issues.md`](docs/06-reference/known-issues.md)。
>
> **权威来源优先级**：`CODING_STANDARD.md`（编码规范） > `docs/`（架构/模块知识库） > `.workbuddy/memory/`（会话记忆，内部） > 本文件（索引与提醒）。
> 规范条款与本文冲突时，一律以 `CODING_STANDARD.md` 与当前源码为准，并反向修正本文。

---

## 1. 项目速览

| 项 | 内容 |
| --- | --- |
| 定位 | 基于 C++20 的通用机器视觉流程框架：视觉算法封装为可动态加载的「工具 Tool」，通过「引脚 Pin」连接成数据流图，由「工程（根 Process）→ 过程（子 Process）」两层容器组织，线程池引擎统一调度 |
| 语言 / 标准 | C++20（`target_compile_features(... cxx_std_20)`） |
| 构建系统 | CMake ≥ 3.21 + Visual Studio 17 2022（MSVC）x64 多配置生成器；预设 version 6 |
| 包管理 | vcpkg，根目录 `E:/Code/vcpkg`，triplet `x64-windows` |
| 日志 | spdlog，统一经 `source/agile_vision/basic/log_service.h` 的 `AGV_LOG_TRACE/DEBUG/INFO/WARN/ERROR/CRITICAL` 宏使用 |
| Qt | 6.8.3（`D:/Qt68/6.8.3/msvc2022_64`）；`source/agv_studio` 的 AGV Studio 使用 Qt Quick/QML，框架模块本身不依赖 Qt |
| 序列化 | 自研二进制协议（graphics Proxy 系列：AGVD 文档帧、拓扑帧与 Proxy 帧） |
| 产物形态 | 各模块 SHARED 库（DLL），Debug 加 `_d` 后缀；`agv_demo` / `agv_smoke_test` 为可执行程序 |
| 外部依赖 | 已完全移除 Ratel，源码按模块并入本仓库，命名空间统一为 `agv`，导出宏统一为 `AGV_*_API` |

---

## 2. 开始工作前（Do this first）

1. **明确任务类型**：写代码 / 改代码、代码审查、架构问题、构建问题，按第 8、9、10、11 节定位。
2. **读权威文档**，不要凭印象：
   - 编码风格：`CODING_STANDARD.md`（规范权威，16 章）。
   - 架构与领域模型：`docs/README.md` 文档地图 → 对应分区文档。
   - 已知问题：动手前扫一眼 `docs/06-reference/known-issues.md`，避免踩已知坑或重复修复。
3. **看清工作树状态**：`git status --short`、`git log -1 --oneline`。当前可能存在未提交改动，勿盲目覆盖或回滚（会话细节见 `.workbuddy/memory/YYYY-MM-DD.md`）。
4. **修改后必须验证**：机械门禁 `python tools/style_check.py source/agile_vision` 零违规 → 构建 → 冒烟测试（命令见第 5 节）。
5. **提交信息用中文**（项目约定）；`.workbuddy/` 为内部记忆数据，默认不纳入提交，除非用户明确要求。

---

## 3. 目录与模块地图

源码位于 `source/agile_vision/`，按依赖自底向上分层：`test → agv_toolbox → core → basic`（低层不依赖高层）。

| 模块目录 | 职责 | 构建目标 | 命名空间 | 导出宏 |
| --- | --- | --- | --- | --- |
| `basic/` | 基础类型、日志、平台宏、时间、并发、有向图、字符串 | `agile_vision.basic`（SHARED） | `agv` | `AGV_BASIC_API` |
| `graphics/` | 自研二进制序列化代理框架 + 几何类型（纯头文件） | 无独立目标，头文件随 basic 安装 | `agv` | `AGV_GRAPHICS_API`（在 basic 目标中定义导出） |
| `system/` | 跨平台动态库加载 | 无独立目标，`dynamic_library_loader.cpp` 编入 basic | `agv`（`DLL_HANDLE` 在全局） | `AGV_SYSTEM_API` |
| `core/` | 领域对象与执行引擎（框架核心） | `agile_vision.core`（SHARED，PUBLIC 依赖 basic） | `agv::core` | `AGV_CORE_API` |
| `test/`、`smoke_test/` | 演示程序 `agv_demo` 与测试 `agv_basic_test` / `agv_smoke_test` / `agv_toolbox_test` | 可执行程序，由 `AGV_BUILD_TESTS` 控制 | 全局（`using agv`、`agv::core`） | — |
| `sample_tool/` | 示例插件（`.agvt`）：插件 ABI、静态元数据与加载链路的参考实现与测试夹具 | `agv_sample_tool`（SHARED，后缀 `.agvt`） | `agv::sample` | `AGV_SAMPLE_TOOL_API` |

`source/agv_studio/` 是 Qt/QML 流程工作台（可执行程序，非框架模块），由 `AGV_BUILD_STUDIO` 控制，详见其 README。

`source/agv_toolbox/` 是工具插件工程（`source/` 下的 sibling，非 agile_vision 子目录）：每个工具 = 一个逻辑插件（`.agvt`）+ 一个 GUI 插件（Qt），命名空间 `agv::toolbox::<tool>`，由 `AGV_BUILD_TOOLBOX` 控制，详见其 README。

`source/agv_uikit/` 是 Studio 与 Toolbox 共用的 UI 展示层（AgvUiKit QML 控件 + `include/agv_uikit/*.h` 纯展示模型），只依赖 Qt，**禁止依赖 `agile_vision/core`**；界面开发统一遵循 [`docs/02-architecture/ui-mvvm-convention.md`](docs/02-architecture/ui-mvvm-convention.md) 的 MVVM 约定。

辅助目录：`tools/`（规范检查/修复脚本，见第 7 节）、`docs/`（知识库）、`cmake/`（包配置模板）、`build/` `install/`（产物，已 gitignore）。

---

## 4. 架构要点（动手前建立的心智模型）

### 4.1 领域对象链

```
Process(root)（工程：一棵根 Process 树）
 ├─ Tool*（工具，多个，组合：随过程销毁）
 │    └─ 两张类型化 Pin 字典（Sink / Source）+ 属性表（Properties）
 ├─ 子 Process（子图/流程，聚合引用：工具按 iid 引用）→ 递归
 └─ 每次执行一个 ExecutionScope（不入库）

Engine（独立实例，使用方持有）── commit / startLoop ──> Process
```

- 工具之间**不直接互调**，只通过 Pin 引用上游 SourcePin 的 DataBuffer 交换数据；`ToolFactory` 负责从 `.agvt` 动态库创建工具实例。
- 连接入口 `Tool::connect()`；类型校验 `Tool::checkPinDataCompatible()` 依赖 `DataSpec::compatibleWith()`（data_type 相等，长度相等或任一方为动态 0）。
- 工具属性（Property）**不是引脚**：由 Tool 子类在构造时 `declareProperty()` 声明，框架负责持久化与反射（`propertyMetadata()`），运行期统一经 `propertyInt/Float/String/Strings()` 读写。
- 执行计划直接基于 `Tool::collectSinkLinkages()` + `stable_topology.hpp` 编译；Pin 直连是唯一运行时真相源。`RelationshipNetwork`/`DirectedGraph` 已删除，不要再维护第二份依赖图状态。
- 持久化集中在 `TopologyCodec`（`core/topology_codec.h`）：领域对象上的 `serializeToBytes/loadBytes` 只是兼容门面；**引脚数据不落盘**，帧里只有结构、引脚元数据、连接表与属性值。
- 运行期上下文用 `ExecutionScope`（`core/execution_scope.h`）：`Engine::commit` 为每个工作创建，`Process::execute(scope, mode)` → `Tool::run(scope)` → `requestOutputData(scope)` 逐层显式下传，**没有 thread-local、没有 RunContext**。core 只提供异步执行；控制流工具需要跑完子过程再继续时用 `process_run_control::RunChildInline(child, scope)`（要求 `scope.engine` 非空，当前线程内联执行）；异步子过程用 `commit(child, cb, &scope)` 继承父令牌与截止时间。

### 4.2 命名空间与导出

- `agv` 根：basic/graphics/system 全部类型（`ByteBuffer`/`String`/`Time`/`ImageData`/`ImageHandle`/`StringProxy` 等）与全局 `DLL_HANDLE`。
- `agv::core`：公共类型 `DataType`/`PinDirection`/`PinKey`/`WkId`/`kNullId`（见 `core/core_typedef.h`）与 `Process`、`Tool`、`SinkPin`/`SourcePin`（互不继承，各自持有 spec/alias，SourcePin 另有 owner 回指）、`ToolProperty`/`PropertyDesc`、`DataSpec`、`DataBuffer`、`Engine` 等。**`PinKey` 在 `agv::core`，不在 `agv` 根**。
- `agv::toolbox::<tool>`：每工具独立命名空间（`StringBranchTool`、`WaitExecTool` 等 10 个工具，逻辑与 GUI 共用）；GUI 公共接口在 `agv::toolbox`。
- 导出宏层级：`cross_platform.h`（平台宏）→ `export_macro.h`（`AGV_WIN_DLL_*` 基础宏）→ 各 `*_export.h`（`AGV_*_API`），全部 `AGV_` 前缀。

### 4.3 运行时/构建机制

- `agv_build_config`（INTERFACE）：统一 C++20、include（build/install 双接口）、spdlog 链接与编译宏、MSVC 警告抑制（`/wd4996 /wd4275 /wd4251`）。
- `agv_add_module(name [extra_srcs...])`：统一 GLOB 源文件、建 SHARED 库、链接公共配置、`DEBUG_POSTFIX _d`、安装目标与头文件。
- 输出目录 `bin/$<CONFIG>`（兼容单/多配置）；安装前缀默认 `install`，可被 preset 的 `installDir` 覆盖；头文件安装到 `include/agile_vision/<module>`，与源码 include 路径一致。
- 消费者：`find_package(AgileVision CONFIG REQUIRED)` → `target_link_libraries(t PRIVATE AgileVision::agile_vision.core)`（导出 `basic/core`；agv_toolbox 插件运行时加载，不参与包导出）。

### 4.4 UI 分层与 MVVM 约定

AgileStudio、AgvToolbox 面板与 AgvUiKit 统一按 MVVM 分层（权威文档：[`docs/02-architecture/ui-mvvm-convention.md`](docs/02-architecture/ui-mvvm-convention.md)）：

- **View（QML）**：只绑定 ViewModel 的 `Q_PROPERTY` / `Q_INVOKABLE` / 信号与纯 Qt 数据，不接触 `agv::core`；`.qml`、`source/agv_uikit/`、`agv_toolbox/interfaces/` 与 `agv_toolbox/tools/*/gui/` 禁止出现 `agile_vision/core`、`agv::core`（`style_check.py` 的 `UI_CORE_COUPLING` 规则拦截）。
- **UI 展示工具层（`source/agv_uikit`）**：共享控件与无状态展示模型（如 `include/agv_uikit/source_pin_tree.h` 的 `SourcePinTreeSnapshot` / `BuildSourcePinTree` / `ParseSourcePinReference`），只依赖 Qt。
- **ViewModel 层**：Studio 根视图模型 `StudioController`（QML 注入 `studio`），Toolbox 面板视图模型 `<Tool>PanelController`（QML 注入 `toolController`）；向 QML 只暴露纯 Qt 类型属性/命令。面板控制器只依赖 `interfaces/tool_view_model.h` 的 `ToolViewModel`（纯 Qt 抽象），不含 core 头。
- **适配器层（`source/agv_toolbox/viewmodel/`）**：领域对象 ↔ ViewModel/UI 快照的映射（`core_tool_view_model.h` 的 `CoreToolViewModel`、`core_source_pin_adapter.h`、`tool_property_adapter.h`），只被宿主/ViewModel 包含，不得进入 QML、`agv_uikit`、`interfaces/` 或 GUI 插件。宿主 `StudioDocument` 用 `CoreToolViewModel` 把 `core::Tool*` 包装为 `ToolViewModel` 后交给 `ToolGuiPlugin::createQuickPanel` / `ToolQmlPanel::createQuickPanel`（传入即转移所有权；插件不链接 `agile_vision.core`）。
- **QWidget 兜底面板**：`ToolPropertyPanel` 只接收 `ToolPropertyFieldView` 字段快照与写回回调，经 `BindToolPropertyPanel(panel, view_model)` 通过 `ToolViewModel` 读写。

---

## 5. 构建、安装与验证（常用命令）

```bash
# 查看预设
cmake --list-presets=all

# 配置（VS 多配置生成器；本地预设继承 vs2022 + vcpkg toolchain）
cmake --preset vs2022-local

# 构建
cmake --build --preset build-debug-local
cmake --build --preset build-release-local

# 安装
cmake --install build/vs2022-local --config Debug
cmake --install build/vs2022-local --config Release

# 冒烟测试（非交互，覆盖序列化往返与反序列化边界）
ctest --test-dir build/vs2022-local -C Debug --output-on-failure

# 编码规范机械门禁（必须零违规）
python tools/style_check.py source/agile_vision
```

**Agent shell 注意**：若环境同时存在大小写重复的 `HTTPS_PROXY/https_proxy` 变量，MSBuild 报 MSB6001；验证命令前加 `env -u https_proxy -u http_proxy` 绕开（普通终端不受影响）。
**多配置生成器**：不要用 `CMAKE_BUILD_TYPE` 判断部署，用 `$<CONFIG>` 生成器表达式。

---

## 6. 编码规范（强制摘要）

编码规范权威来源为根目录 [`CODING_STANDARD.md`](CODING_STANDARD.md)（16 章，规则 + 正例/反例）。下面只列**最易违反的强制项**，细节以原文为准：

| 条目 | 强制要求 |
| --- | --- |
| 语言与平台 | C++20；平台相关代码用平台头条件编译隔离，业务代码不散落 `_WIN32` 等原生宏 |
| 注释 / 字符串 | 注释与解释性文字用中文（MIT 头模板除外）；**日志消息用英文**；UI 文本用英文源文 + `tr()`，禁止硬编码中文 |
| 文件后缀 | `.h` 普通声明；`.hpp` 模板/header-only；模板实现不进 `.cpp` |
| Include Guard | `#ifndef` 风格，宏名 `__<文件名去后缀>_h__` / `_hpp__`；禁止与 `#pragma once` 混用 |
| 包含顺序（.cpp） | 自身头文件 → 跨模块（`agile_vision/...` 完整路径）→ 标准库 → 第三方 |
| 命名空间 | 遵循 `agv` / `agv::core` / `agv::toolbox::<tool>`；头文件禁 `using namespace`；文件内辅助类型放匿名命名空间；**命名空间体内每行缩进 4 空格，全库禁 tab** |
| 命名 | 类/结构体/枚举/概念 PascalCase；函数 camelCase 动词开头；**类成员 snake_case + 尾 `_`**；**结构体成员 snake_case 无尾下划线**；局部/全局 snake_case；常量 `k` + PascalCase；宏全大写下划线；`using` 而非 `typedef`；别名 `Ptr/SPtr/UPtr`、容器 `List/Dict` |
| 枚举 | `enum class` 成员加 `k` 前缀；跨 C 边界朴素枚举用 `MODULE_` 前缀 |
| 空格与缩进 | 关键字后不加空格（`if(1)`）；缩进 4 空格禁 tab；`case` 相对 `switch` 缩进 4 空格；三元表达式一行写完 |
| 语句结构 | 一行一语句；`if/while/for` 体必加 `{}`；`}` 与 `else if` 同一行；类 `public/protected/private` 各只出现一次；构造/析构置于所在访问域末尾；初始化列表逗号后置；参数 >5 或含 lambda 时一参一行且每层 `)` 独占一行 |
| 行宽 | 每行 ≤160 列（全角按 2 列）；二元操作符与 `?:` 不跨行，超长靠具名中间量/辅助函数改写，不靠断行 |
| 内存 | 拥有用 `shared_ptr/unique_ptr`（别名 `SPtr/UPtr`）；非拥有用裸指针；禁裸 `new/delete`（工厂配自定义删除器、链表内部节点管理等既有例外保留）；成员声明处初始化 |
| 序列化 | `serializeToBytes()` / `loadBytes(ptr,size)`（返回消费字节数，失败 0）；不直接序列化结构体内存 |
| 日志 | 统一 `AGV_LOG_*` 宏（英文 + 上下文）；业务代码禁直调 `spdlog::xxx`（级别配置例外）；不用异常做流程控制 |
| Qt UI | 静态控件/布局/尺寸优先在 `.ui`（如果使用 Qt5）或 `.qml`（如果使用 Qt6）定义，C++ 只做 ViewModel 绑定、信号槽与动态内容 |
| CMake | 根脚本统一管理；Debug 产物 `_d` 后缀；多配置不用 `CMAKE_BUILD_TYPE` 判断部署 |

---

## 7. 质量门禁与工具链

`tools/` 下三个 Python 脚本**共享同一套判定逻辑**（修复器 `import style_check`），避免「门禁 0 违规但改写把形态改回去」的静默失配。

| 脚本 | 作用 | 用法 |
| --- | --- | --- |
| `style_check.py` | 只读机械校验，退出码 0/1/2（无违规/有违规/目录不存在） | `python tools/style_check.py source/agile_vision` |
| `style_fix.py` | 批量修复命名空间整块缩进（§5），从内到外加 4 空格 | `python tools/style_fix.py [根目录]` |
| `style_fix_braces.py` | 批量修复控制流大括号（§8.2），从后往前插入 | `python tools/style_fix_braces.py [根目录]` |
| `ci/run_ci.ps1` | 一键 CI：配置→构建→ctest→规范门禁（本地与 Actions 共用） | `powershell -File tools/ci/run_ci.ps1 -VcpkgRoot E:/Code/vcpkg` |

`style_check.py` 主要规则 ID（以脚本实现为准）：`TAB`、`LONG`、`PRAGMA_ONCE`、`HEADER_USING_NS`、`NS_INDENT`、`SPACE_KW`、`NO_BRACE`/`BRACE_NEXT_LINE`/`BRACE_SAME_LINE`/`INLINE_NO_BRACE`、`MULTI_STMT`、`ELSE_SEPARATE`/`ELSE_IF_SEPARATE`、`COMMA_FIRST`、`OP_EOL`、`TERNARY_BREAK`、`LOG_CHINESE`、`PLATFORM_MACRO`、`TYPEDEF`、`ENUM_MEMBER`、`CONSTEXPR_NAME`、`UI_CORE_COUPLING`。

界面改动另需分别跑 `python tools/style_check.py source/agv_uikit`、`python tools/style_check.py source/agv_toolbox` 与 `python tools/style_check.py source/agv_studio`；`UI_CORE_COUPLING` 对 `agv_uikit/` 与全部 `.qml` 生效。

**门禁覆盖不全**：机械扫描不检查 guard 宏名、`§3.2` 包含顺序、MIT 头、命名（§6）、类结构、参数列表（§8.5）、内存（§9）、日志上下文（§12）等语义项；这些必须人工审查。提交前流程：跑检查器 → 用修复器整改 → **再跑一次检查器复核** → 人工审查语义项 → 构建/测试 → 中文提交信息。

---

## 8. 常见扩展路径

| 场景 | 关键步骤（详见 `docs/05-development/extension-guide.md`） |
| --- | --- |
| 新增标准工具 | 在 `agv_toolbox/tools/<tool>/` 下建 `logic/`（契约头 + 工具类 + `plugin_entry.cpp`）与 `gui/`（Qt 面板 + 插件入口）两个子工程；工具类继承 `agv::core::Tool`，实现 `getClsGuid()` / `requestOutputData(ExecutionScope&)`，构造函数中 `declareSinkPins/declareSourcePins` 一次性声明端口、`declareProperty()` 声明属性；`logic/CMakeLists.txt` 调 `agv_toolbox_add_logic_plugin` |
| 新增可加载插件 | 复制 `sample_tool/` 起步：改 clsid、引脚与属性（可删除 `GetToolMeta`/静态数组由探针反射，或继续提供并同步校验），导出基础 C 符号与必备的 `GetToolLayoutVersion`；产物后缀 `.agvt`；见 `docs/05-development/extension-guide.md` §10.1.1 |
| 新增框架模块 | 新建目录 + `CMakeLists.txt`，用 `agv_add_module()`，定义 `AGV_<MODULE>_API` 导出头，在根 `CMakeLists.txt` 按依赖顺序 `add_subdirectory`，include 用 `agile_vision/<module>/...` |
| 调整 Pin 连接 | 只改 `Tool::connect()` 一处真相源；同步 `DataSpec::compatibleWith()` 校验；执行计划在 `stable_topology` 中判环，不要维护第二份连接状态 |

---

## 9. 常见陷阱（务必避开）

| 陷阱 | 正确做法 |
| --- | --- |
| 头文件写 `using namespace` | 规范禁止，检查器拦截；改显式限定 |
| 把 `PinKey` 当成 `agv` 根类型 | 它在 `agv::core`（`core/core_typedef.h`） |
| 导出宏与命名空间错配 | core 的业务类与公共类型都在 `agv::core`；仅 basic/graphics/system 类型在 `agv` 根；模板特化放在模板所在空间 |
| 直接调用 `spdlog::xxx` | 用 `AGV_LOG_*` 宏（级别配置例外） |
| 多配置用 `CMAKE_BUILD_TYPE` | 用 `$<CONFIG>` 生成器表达式 |
| vcpkg spdlog 与 `SPDLOG_USE_STD_FORMAT` 混用 | 会 LNK2001；vcpkg spdlog 用 fmt 后端，勿自定义该宏 |
| 用 `typedef` / 裸 `new` / 行尾二元操作符 | 用 `using` / 智能指针 / 具名中间量改写 |
| 在 `tools/style_check.py` 与修复器各写一套判定 | 修复器必须 `import style_check` 复用判定函数 |
| 改 `Tool`/`SinkPin`/`SourcePin`/`ToolProperty` 的成员或虚函数却不升版本 | 必须递增 `kToolLayoutVersion`（当前 v13：v6 去掉 ProcessManager，v7 DataBuffer 增加图像 owner，v8 ImageData 多平面，v9 ImageData 统一 pixel_format + planes，v10 宿主 Process/Engine 布局调整，v11 移除 Pin deprecated 并调整 PinMetaC 元数据 ABI，v12 移除 DataSpec.subtype/major_type 改名 data_type 并增加 PropertyEditorHint，v13 PinDesc 拆解并把 spec/alias 下放到 SinkPin/SourcePin（SourcePin 另保留 owner，setOwner 私有））；否则按旧 SDK 编译的插件会被宿主拒绝加载（有意为之：宁可加载失败也不要运行时崩溃） |

---

## 10. 当前状态与已知问题（截至 2026-12-19）

- 截至 2026-12-19，最近一次已推送提交以 `git log origin/main -1 --oneline` 为准（其后改动以 `git status` / `git log` 为准）；历次改造记录见 `docs/06-reference/change-history.md`，最新复审见 `docs/06-reference/architecture-review-2026-12-18.md`。
- 机械门禁当前 0 违规；但存在已知盲区需人工覆盖：`}else` + 换行 `{` 形态（正则只匹配行首 `else`）、裸 `|`/`<<` 跨行（`OP_EOL` 未覆盖）、guard 带路径前缀、`.hpp` 用 `_h__`、缺 `Creator:` 头、错误日志缺上下文等。详见 `docs/06-reference/code-review-2026-11-28.md` 与 `known-issues.md`。
- 已知技术债：公开迭代器/裸指针的线程契约；详见 `docs/06-reference/known-issues.md` 与 `docs/06-reference/architecture-review-2026-12-18.md`。`dynamic_library_loader.cpp` / `array_x.hpp` 仍有历史异常用法；`install/include` 头文件可能滞后，需重新 `cmake --install` 同步。
- 外部插件若引用旧 C ABI 类型名（`AgvBytes`→`ByteBuffer` 等）需同步新名（C ABI 结构体仅改名，布局不变）。
- 已完成的结构改造：第 14 组引脚去继承化（删 `ToolPin`/`ConsumeInfo`）、第 15 组属性体系（`PropPin` → `declareProperty` + `property*`，拓扑帧 v2/`PRPS` 段，ABI v3）、第 16 组键生命周期与插件闭环（`PinKey` 改 `std::string`、示例插件 `sample_tool` + 端到端测试）、第 17 组属性控制权（默认值/`resetProperty`、`setPropertyValidator`/`setPropertyChangedHandler` 回调、`propertyBytes` 复杂状态逃生口）、第 18 组 ABI v4（并列默认值数组，未改 `PropertyMetaC` 布局）、第 19 组 Pin 语义清理（`PinType` → `PinDirection{kIn,kOut}`，帧 v3 引脚记录去掉载荷槽，引脚数据不落盘）、第 20 组持久化抽离（新增 `TopologyCodec`，领域对象的序列化方法降为门面）、第 21 组类布局 ABI（`kToolLayoutVersion` 精确匹配 + 反例夹具）、第 22 组执行模型（同步执行注入 engine、并行层走线程池、cancel 自等拦截）、第 23 组计划驱动默认执行（稳定拓扑序 + 计划缓存/失效 + `runInConfiguredOrder` 逃生口）、第 24 组执行作用域（`ExecutionScope` + 共享 `AbortToken`，子过程继承取消/超时）、第 25 组判环并入计划与异步取消级联（`validateExecutionPlanRecursive`、`AbortToken` 父链）、第 26 组 Tool 布局 ABI v2（`requestOutputData(ExecutionScope&)` 显式传参）、第 27 组控制流工具（`LoopControl` + Break/Loop/Condition，删除 `serialize_policy.h`）、第 28 组移除 RunContext 与 thread-local（scope 全显式传参，`commit` 带父 scope、`Procedure::run` 返回工作号）、第 29 组 Pin 布局一次性声明并封闭（`declare*Pins` + `sealPinLayout`，加载严格校验）、第 30 组 SinkPin fallback（`dataBuffer()` 已绑定读上游、未绑定读默认，Property 保持纯配置）、第 31 组 source/sink 统一命名（`SinkPin/SourcePin`，连接词汇 source/sink）、第 32 组移除 SourceRef（`SinkPin` 持有 `SourcePin*` + `PinKey`，去掉 `data_location`，拓扑帧 v4）、第 33 组子图从 Tool 移到 Process（删除 `ProcessManager`，控制流工具按 iid 引用子图，拓扑帧 v5）、第 34 组分支与异步触发工具（`ConditionBranchTool` 多路分支 + 共享子图，`AsyncExecTool` 异步提交子过程）、第 35 组工具组合所有权（`tools_` 改 `ToolUPtr`；子过程按评审保留 `shared_ptr` 共享持有）、第 36 组移除冗余中断（删 `Process::setInterrupt`/`interrupt_`，取消统一走 `ExecutionScope`）、第 37 组移除冗余 active child（删 `setActiveChildIid/activeChildIid/getActiveChildProcess` 与帧内 `active_iid`，拓扑帧 v6）、第 40 组删除 Procedure（方案直接持有根 Process，删 `active_run`，拓扑帧 v7 且不兼容旧方案帧）、第 41 组 Solution 运行模式（`RunMode{kSingle,kLoop}` + `RunOptions`、`stop()/isRunning()`）、第 42 组统一异步执行（删 `Engine::syncRunProcess` 与 `Process/Solution` 公共同步入口，`Engine::commit` 增加 `ProcessRunMode`）、第 43 组删除 Solution（工程 = 根 Process 树，Engine 独立并提供 startLoop，删除方案帧）、第 44 组 Process 执行必须经 Engine（删 `std::async` 回退，内联子过程同样要求 engine）、第 45 组 Process 结构编辑安全（结构锁 + 执行期拒绝，修复结果登记竞态）、第 46 组 Process 严格单父树与单引擎执行约束（treeMutex、active_engine_）、第 47 组配置写入门禁/线程池身份/结果句柄（canModifyConfiguration、isWorkerThread 按池身份、runBatch 语义、commitWithResult）、第 48 组插件工厂线程安全/clsid 唯一/元数据一致性（ToolFactory 锁、探针校验）、第 49 组 P2 清理与整树快照（ProcessRunMode 移动、递归结构锁、codec 逐层加锁、删除空壳与无调用接口）、第 50 组序列化辅助统一（portable_stream 通用帧头、core 复用端序原语）、第 51 组构建门禁与文档拆分（/W4+/WX、外部头抑制、change-history 拆分）、第 52 组测试拆分与 ASan（`agv_basic_test` 独立目标、`AGV_ENABLE_ASAN`、CI asan 任务）、第 53 组测试三目标收尾（`agv_toolbox_test`、`test_common.h`）、第 54 组 process_run_control 精简（只保留 RunChildInline/Wait）、第 55 组配置门禁原子化与 Process 树生命周期（配置写入持宿主结构锁、析构解绑子过程、子树执行检查、toolSnapshot）、第 56 组 Engine 循环停止安全（工作线程 stopLoop 延迟 join、可中断间隔）、第 57 组拓扑事务式加载（计数上限、两遍校验/应用、异常边界）、第 58 组插件边界加固（空 clsid/异常隔离/creator clsid 校验/锁外构造）、第 59 组 Engine 边界语义收敛（0 线程钳制、入队失败回滚 lastWorkId、Wait 完成标记）、第 60 组 DataBuffer/ImageData 所有权 API（ImageHandle、getImageHandle/setImageValue/snapshot 句柄）、第 61 组运行时 iid 唯一性（工具/子过程 append 与反序列化拒绝重复 iid）、第 62 组执行计划算法统一（stable_topology.hpp 共享稳定分层 Kahn）、第 63 组 DataBuffer 值拷贝访问器（getStringValueCopy/getAllBytesValuesCopy，内部调用迁移）、第 64 组 Engine 提交预占与析构清理（reserved_engine_ 消除跨引擎提交窗口、ThreadPool::shutdown、排队工作 fulfilled）、第 65 组 Engine 身份防 ABA（Engine::id 唯一 id 替代 last_engine_ 指针比较）、第 66 组零间隔失败循环退避（失败后默认 10ms 退避）、第 67 组插件异常边界夹具与卸载期异常修复（call_plugin 在 DLL 仍加载时捕获入口异常）、第 68 组 install 消费者验证（tools/ci/consumer + test_install_consumer.ps1，CI 安装后验证）、第 69 组确定性反序列化变异测试（DataSpec/DataBuffer/GlobalVariable/Process）、第 70 组 Engine 边界语义收尾（wait 淘汰语义回归、自身线程析构 fail-fast）、第 71 组插件静态元数据可选化（无 GetToolMeta 时探针反射生成并缓存元数据）、第 72 组 DataBuffer 旧访问器弃用标记（[[deprecated]]）、第 73 组 SyncExecTool 实现（ProcessIID + RunChildInline 同步子过程）、第 74 组 CI 跨平台/TSan/ASan 扩展（Linux 与 TSan 任务、ASan smoke、Threads/dl 链接）、第 75 组 DataType 文档对齐（kUnk 哨兵与移除辅助同步）、第 76 组复审后续（Linux demo、ABI v10、Engine 析构回调/预占回滚、getImageValue 弃用与文档纠偏）、第 77 组低优先级清理（nameCopy/alias 弃用、DirectedGraph unique_ptr、移除 DbgTracker/Tool::clone、授权头统一、DataBuffer codec helper）、第 78 组批量标量数组序列化（WriteScalarArray/ReadScalarArray、DataBuffer 整段复制）、第 79 组点类型拆分（graphics_typedef.h 拆出 point2.hpp / point3.hpp）、第 80 组移除 point.h 与 kPi（std::numbers::pi）、第 81 组移除 Pin deprecated 与 ToolStatus 枚举（布局 v11 / 元数据 ABI v5 / 拓扑 v8）、第 82 组 DataSpec 动态长度兼容、第 83 组删除 DataSpec.subtype、data_type 改名与属性 editor_hint（布局 v12 / 元数据 ABI v6 / 拓扑 v9）、第 84 组 core Document 与 .agvflow（AGVD 文档帧）、第 85 组 Document 版本兼容策略、第 86 组第一代拓扑格式去兼容分支（当前只接受拓扑 v9）、第 87 组移除 RelationshipNetwork/DirectedGraph、第 88 组 PinDesc 拆解（布局 v13）、第 89 组收紧 Pin owner（删除 SinkPin owner，SourcePin::setOwner 仅 Tool 可用）、第 90 组删除全部 deprecated 接口、第 91 组 SourcePin attach/detach 改名为 addSinkPin/removeSinkPin、第 92 组移除 package 模块。详见 `docs/06-reference/change-history.md`（第 14–92 组）。
- 扩展点约定：**不要为了给子类加钩子而新增 Tool 虚函数**——vtable 变化会让既有插件无法加载；用 `std::function` 回调（参见 `setPropertyValidator`）。

---

## 11. 协作约定

1. **事实来源**：以当前源码与 `CODING_STANDARD.md` 为准；文档与代码冲突时先修代码认知再同步文档。
2. **不擅自提交 / 推送**：除非用户明确要求；提交信息一律中文。
3. **`.workbuddy/` 是内部数据**：不删除、默认不入库；会话记忆写在 `.workbuddy/memory/YYYY-MM-DD.md`。
4. **验证闭环**：任何代码改动都要跑门禁 + 构建 + 冒烟测试，确认无 error/无警告再汇报。
5. **透明汇报**：无法确认的事项显式标注「待核实」，不臆测；未实现功能明确说明。
