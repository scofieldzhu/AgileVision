# AgileVision 全盘代码审查报告（2026-11-28）

> **注（2026-12-12）**：本报告为历史快照。文中引用的 `basic/string_proxy.h/.cpp` 已于 [已知问题第 39 组](known-issues.md) 整体删除，其行号引用已失效；规则结论仍有效。

## 1. 审查概况

| 项目 | 内容 |
|---|---|
| 审查依据 | 仓库根目录 `CODING_STANDARD.md`（项目编码规范权威来源） |
| 审查范围 | `source/agile_vision/` 下全部源码：105 个文件（`.h` 57、`.hpp` 12、`.cpp` 36），约 11,580 行；根 `CMakeLists.txt`、`CMakePresets.json`、`cmake/`、`tools/` |
| 审查方式 | ① 机械门禁 `python tools/style_check.py source/agile_vision`；② 补充脚本扫描 guard / MIT 头 / 参数列表 / 日志上下文 / 注释语言 / 访问域；③ 三路人工逐文件语义复核（basic/geometry/package/system、core 前段、core 后段/stdtool/test/smoke/CMake）；④ 第 7 节为同日二次全盘复核（类型改名后） |
| 机械门禁结果 | **0 处违规**（工具覆盖 §3.1 pragma、§5 命名空间缩进、§8.1/§8.2、§8.4、§8.6、§8.7 部分形态、§10、§12 日志中文）；注意门禁仍有盲区，见第 7.2 节 |
| 补充说明 | 报告主体基于第 6 节整改后的工作树快照；第 7 节基于类型改名后未提交的工作树（35 个文件改动）。审查全程只读，未修改任何源码 |

机械门禁通过不等于符合规范：`style_check.py` 不检查 §3.2 包含顺序、§3.1 guard 宏名正确性、§4 文件头、§6 命名、§8.3 类结构、§8.5 参数列表、§9 内存、§12 日志上下文等，本次问题主要集中在这些盲区。

## 2. 结论摘要

| 等级 | 类别 | 数量 | 说明 |
|---|---|---:|---|
| 高 | 违反硬约束且影响可维护性/正确性 | 约 20 | `.hpp` guard 后缀、控制流大括号、二元操作符跨行、裸 `new/delete`、异常做流程控制、共享状态无锁读取 |
| 中 | 命名、参数列表、日志上下文、包含顺序等 | 约 90 | 其中 §8.5 约 50 处、§12 日志上下文 40 处 |
| 系统性 | 全库统一但与规范文本冲突 | 2 类 | include guard 前缀（69 个头文件）、MIT 头缺 `Creator`（105 个文件） |
| 建议 | 规范表述与工程实践需对齐 | 约 15 | `.cpp` 中 `using namespace`、CMake 选项、QtConcurrent 适用性等 |

**总体判断**：机械排版质量较好（无 tab、无超 160 列、无真实关键字空格违规），但接口命名、参数列表形态、日志上下文、头文件 guard 与文件头模板存在成片偏差；`style_check.py` 的 0 违规不能作为“符合规范”的充分证据。

## 3. 详细发现

### 3.1 高优先级（确定违规）

| 条款 | 位置 | 问题 | 建议 |
|---|---|---|---|
| §3.1 | 全部 12 个 `.hpp`（`basic/id_seed.hpp:28`、`core/directed_graph.hpp:28`、`geometry/{array_x,circle,default_creator,dict_proxy,element_proxy,is_serializable,line,proxy_combine,rect,vec_proxy}.hpp`） | 模板头 guard 以 `_h__` 结尾，规范要求 `_hpp__` | guard 改为 `__<文件名>_hpp__`，同步 `#define` 与末尾注释 |
| §8.2 | `smoke_test/smoke_test.cpp:306,307,308` | 三个 `if` 无 `{}` 且语句体与条件同行 | 加大括号并换行 |
| §8.7 | `core/serialization_frame.h:74-77` | `|` 留在行尾、`<<` 出现在续行首，二元操作符跨行 | 提具名中间量或改写为单行表达式（当前工具未覆盖裸 `|`） |
| §9 | `core/solution.cpp:47` | `return new Procedure("")`，裸 `new` 且所有权不明 | 改 `std::make_unique`，返回 `UPtr`/`SPtr` |
| §9 | `core/directed_graph.hpp:156,176` | `new ArcNode` / `delete target_arc_node` 裸管理 | 由智能指针或容器持有，删除手工 `delete` |
| §9 | `geometry/default_creator.hpp:51` | `new object_type()` 返回裸指针 | 改 `std::make_unique`，接口返回 `*UPtr` |
| §12 | `system/dynamic_library_loader.cpp:34,86,122` | 定义并使用 `THROW_EXCEPTION_OF_METHOD_NOT_IMPL()`，以异常做流程控制 | 改返回 `false`/`nullptr` + `AGV_LOG_ERROR` 记录上下文 |
| §12 | `geometry/array_x.hpp:102` | `operator[]` 抛 `std::out_of_range` 做流程控制 | 按项目约定改返回码/断言 |
| §13 | `core/data_buffer.cpp:386,452,502,564,627` | `getIntPointer() const` / `getFloatPointer() const` / `getImagePointer() const` / `getStringValue() const` / `getAllBytesValues() const` 读共享状态未持锁，而写路径持 `unique_lock` | 加 `std::shared_lock`；`getAllBytesValues()` 还应返回值快照而非内部容器引用 |
| §13 | `basic/log_service.cpp:45-53` | 全局 logger 由 `SetLogger` / `GetLogger` 无锁读写，存在数据竞争 | 加互斥保护或以原子方式替换 |

`data_buffer.cpp:386` 已抽样复核：同文件 `getFloatValue()` 等读路径使用 `std::shared_lock`，而 `getIntPointer() const` 直接读取 `ds_` 与 `fundamental_bytes_`，确属读写竞争。

### 3.2 中优先级（确定违规）

#### §3.2 包含顺序（9 处）

| 位置 | 问题 |
|---|---|
| `core/data_buffer.cpp:29-34` | 标准库头在自身头之前；跨模块头 `geometry/` 排在 `basic/` 之前 |
| `core/engine.cpp:30-33` | `<algorithm>` 在跨模块头之前 |
| `core/global_variable.cpp:30-33` | `geometry/` 排在 `basic/` 之前 |
| `core/solution.cpp:29-36` | `<ranges>` 夹在自身头与跨模块头之间 |
| `core/process.cpp:28-30` | 标准库头在自身头 `process.h` 之前 |
| `core/relationship_network.cpp:29-31` | 标准库头在自身头之前 |
| `basic/dbg_tracker.cpp:32` | `log_service.h` 置于 `<filesystem>` 之后 |
| `basic/string_proxy.cpp:33-34` | 跨模块头置于标准库之后 |
| `smoke_test/smoke_test.cpp:27-55` | 标准库头置于 `agile_vision/...` 之前 |

统一顺序：自身头文件 → 跨模块完整路径头（按模块字母序）→ 标准库 → 第三方。

#### §6 命名（约 25 处）

| 位置 | 问题 | 建议 |
|---|---|---|
| `basic/log_service.h:21,23`、`basic/log_service.cpp:45-52` | `SetLogger` / `GetLogger` 非静态工厂却用 PascalCase；全局 `gLogger_` 用 PascalCase + 尾下划线 | 改 `setLogger` / `getLogger`、`g_logger`（同步全部调用点） |
| `core/core_typedef.h:84` | `using wkid_list`（snake_case，非 `List` 后缀） | `WkidList` |
| `core/engine.h:88,89` | `WorkTableType` / `ResultTableType` 为字典别名，缺 `Dict` 后缀 | `WorkDict` / `ResultDict` |
| `core/directed_graph.hpp:75-78` | `graph_list_type`、`visit_map`、`vertex_key_list_type`、`vertex_key_list2_type` | `GraphList`、`VisitDict`、`VertexKeyList`、`VertexKeyList2` |
| `core/tool_factory.h:65` | `DllLoaderPtr` 实际是 `shared_ptr`，应带 `SPtr` | `DllLoaderSPtr` |
| `stdtool/string_process_tool.h:40-42`、`stdtool/wait_process_tool.h:41-42` | `PK_P_*` 常量非 `k` + PascalCase | `kProcessIidListPinKey` 等 |
| `test/test_solution.{h:32,cpp:52,65,77,85}` | `Test_Solution` / `InitToolFactory` / `InitProcess` / `InitProcedure` 非 camelCase | `testSolution` / `initToolFactory` / ... |
| `test/test_solution.cpp:44-48` | `sToolFactory`、`sLocalImage2dClsId` 匈牙利命名；`PK_P_*` / `PK_O_*` 常量命名 | snake_case 与 `kXxx` |
| `basic/basic_typedef.h:47,58-61` | 容器别名 `ByteVec`、`AgvBytes`、`AgvMultiBytes`、`AgvMultiString` 无 `List` 后缀 | 统一 `*List`（历史兼容别名可保留并标注） |
| `system/system_typedef.h:36` | 类型别名 `DLL_HANDLE` 全大写 | `DllHandle` |
| `geometry/{proxy_combine,vec_proxy,dict_proxy}.hpp` 中 `SerializeToBytes` / `LoadBytes` | 静态工具函数非静态工厂却用 PascalCase | `serializeToBytes` / `loadBytes`（注意与同名成员区分） |

#### §8.5 参数列表（约 50 处，均为确定违规）

- **短参数折行 30 处**：`smoke_test/smoke_test.cpp` 的 `Check(...)` 等两参数调用折成两行；已逐条计算，合并后全部 ≤160 列，按规范必须写在同一行。代表行：`238, 310, 353, 380, 383, 387, 389, 403, 415, 417, 456, 463, 475, 504, 528, 532, 549, 554, 584, 588, 611, 650, 655, 659, 668, 696, 725, 740, 765, 779`。
- **含 lambda 未按一参一行展开 15 处（脚本确认的典型形态）**：`basic/thread_pool.cpp:44`、`core/data_buffer.cpp:555,585`、`core/engine.cpp:144`、`core/output_pin.cpp:52,62`、`core/process.cpp:339,408,421,428`、`core/process_manager.cpp:78,123`、`core/solution.cpp:215`、`core/tool_factory.cpp:244`、`stdtool/string_process_tool.cpp` 等；另有 `smoke_test.cpp:376,545,580,854,499` 等嵌套/多行形态。
- **其他折行形态**：`basic/string_proxy.cpp:172`（`std::sprintf` 多参数挤行）、`system/dynamic_library_loader.cpp:47`（`FormatMessageA` 首参数未另起行、续行对齐左括号）、`core/tool.cpp:241-242`（5 参数无 lambda，合并约 149 列仍折行）、`stdtool/string_process_tool.cpp:71-72`（4 参数日志折行）。

#### §12 日志上下文（40 处）

`AGV_LOG_ERROR/WARN` 消息无上下文占位符与实参。代表位置：

- `core/data_buffer.cpp:252,314,337,353,357,369,389,403,419,423,435,455,469,485,505,542,567,581,595,617`（20 处，多为 `"Data buffer is not integer type!"`、`"Invalid param 'vp' or 'size'!"`）
- `core/engine.cpp:150,167,258`（`"Null process pointer!"` 等）
- `basic/string_proxy.cpp:253,280`、`basic/thread_pool.cpp:65,89`
- 其余见补充扫描结果，按模块分布总计 40 处

建议：日志中至少带上类型/索引/参数值/对象标识，例如 `"Data buffer type mismatch: expect={}, actual={}, buffer={}"`。

#### §1 注释语言与其他

| 位置 | 问题 |
|---|---|
| `core/procedure.cpp:43` | 行尾注释 `// same iid with procedure's` 为英文 |
| `core/tool.cpp:470,627` | `//disconnect pin relationship.`、`//other stuffs` 为英文 |
| `stdtool/string_process_tool.cpp:87,92` | `// sync mode`、`// async mode` 为英文 |
| `stdtool/wait_process_tool.h:37` | `@brief` 说明为英文 |
| `core/engine.cpp:172` | `//push to thread pool!` 为英文 |
| `smoke_test/smoke_test.cpp:1-6` | 文件头 MIT 注释缺 `File:` / `Creator:` 字段 |
| `core/directed_graph.hpp:2` | 项目简介写为 `Ratel is a application framework`，应为 AgileVision |

### 3.3 系统性约定冲突（需决策后统一整改）

| 条款 | 范围 | 现状 | 说明 |
|---|---|---|---|
| §3.1 | **69 个头文件**（全部 `.h`/`.hpp`） | guard 统一为 `__agile_vision_<模块>_<文件>_h__`，规范要求 `__<文件名>_h__`（`.hpp` 用 `_hpp__`） | 全库一致且唯一，属于规范文本与项目既有约定的冲突：要么批量改名（含 12 个 `.hpp` 后缀），要么在规范中显式允许路径前缀 |
| §4 | **105 个源文件** | 文件头有 `File:` 与 `Copyright (c) YYYY-YYYY ...`，但**全部缺 `Creator:`**，年份分隔符和 `All rights reserved.` 也与模板不完全一致 | 历史模板遗留；建议批量补齐模板并记录创建者，或明确“历史文件豁免、新文件严格执行” |
| §5 | 约 11 个 `.cpp`（`core/global_variable.cpp:35`、`core/tool_pin.cpp:31`、`core/process.cpp:39`、`core/procedure.cpp:37`、`core/tool.cpp:37`、`core/tool_factory.cpp:34`、`stdtool/string_process_tool.cpp:36`、`stdtool/wait_process_tool.cpp:36`、`test/test_solution.cpp:37-39` 等） | `.cpp` 中 `using namespace agv` / `agv::core` / `std::filesystem` | 规范仅禁止头文件使用；`.cpp` 为“优先显式限定”，属可整改项，非硬性违规 |
| §5 | `core/engine.h:77`、`core/engine.cpp:47` | 文件内辅助类型 `RunThreadTask` 通过 `friend` 暴露到头文件，未放匿名命名空间 | 建议改为匿名命名空间内类型 + 公开回调接口 |
| §14 | `CMakeLists.txt:66-68` | MSVC 仅 `/wd4996 /wd4275 /wd4251`，未显式 `/W4 /utf-8` | §1 要求根脚本统一配置编译器警告与编码；建议补齐或说明由预设注入 |
| §14 | `test/CMakeLists.txt`、`smoke_test/CMakeLists.txt` | 子目录自行 `GLOB` 源文件并维护依赖 | §14 要求源文件与依赖统一在根脚本；建议收敛 |
| §13 | `core/process.cpp:305-387` | 并行执行用 `std::async` / `std::future` | 规范建议优先 `QtConcurrent::run` / `QFutureWatcher`；本项目未使用 Qt，建议确认规范适用性或在规范中豁免 |
| §7 | `stdtool/wait_process_tool.cpp:69` | `timeout * 1000` 秒转毫秒裸字面量 | 提取具名常量或改用 `std::chrono::duration_cast` |

## 4. 整改建议（按优先级）

1. **先补工具门禁**：`style_check.py` 增加 §8.5 参数列表形态（含 lambda 展开、短参数合并 ≤160 判定）、§8.7 裸 `|` / `&` 行尾、§3.2 包含顺序、§3.1 guard 宏名与后缀、§4 MIT 模板字段、§6 命名/别名后缀、§12 日志上下文。检查器与改写器继续共用同一判定逻辑。
2. **一轮批量整改**（可安全自动化）：30 处 `Check(...)` 折行合并、12 个 `.hpp` guard 后缀、69 个 guard 前缀（需先决策）、105 个文件头 `Creator`（需先决策）、9 处包含顺序、§6 别名与常量改名。
3. **人工改写**：`serialization_frame.h:74-77` 表达式、`data_buffer.cpp` 无锁读、4 处裸 `new/delete`、异常流程控制、含 lambda 的参数列表、日志上下文补全。
4. **规范对齐**：明确 guard 前缀是否豁免、历史文件 MIT 头是否豁免、非 Qt 项目是否适用 `QtConcurrent` 条款，避免“全库一致但全库违规”的长期状态。

## 5. 审查覆盖

- 已逐一审查：`basic/`、`core/`、`geometry/`、`package/`、`system/`、`stdtool/`、`test/`、`smoke_test/` 全部 105 个源码文件，根构建脚本与检查工具。
- 未发现问题的条款：§2 目录分层与 Qt 布局（本项目无 UI 代码）、§10 导出宏/平台宏（业务代码未散落原生宏）、§11 序列化（`loadBytes` 均返回消费字节数，未直接序列化结构体内存）、§8.3 访问域唯一性（扫描 0 重复；仅 `TestTool` 构造位置 1 处），§8.6 行宽、§8.1 tab。
- 本报告为静态审查；§8.2 专项整改后已补做构建与冒烟测试，其余并发/日志问题的运行期影响仍需结合测试进一步确认。

## 6. §8.2 专项整改（同日补录）

### 6.1 评审清单与工具更新

- `CODING_STANDARD.md` §16 评审清单原只有「一行一条语句 + 控制流必加 `{}`」一条，已拆为四条，完整覆盖 §8.2：① 一行一条语句且语句体不与条件同行；② 控制流左大括号与关键词同一行；③ `if`/`while`/`for` 必加 `{}`；④ `}` 与 `else`/`else if` 同行。
- `tools/style_check.py` 新增规则：`BRACE_SAME_LINE`、`INLINE_NO_BRACE`、`ELSE_IF_SEPARATE`，并重写 `MULTI_STMT` 判定（按括号深度统计分号，忽略 `for` 头）；同时将逐行检查抽取为 `check_lines()`。
- `tools/style_fix_braces.py` 重写为调用 `style_check.check_lines()` / `control_headers()` 的共享判定，覆盖上述四条子规则；检查器与修复器不再各写一套逻辑。

### 6.2 整改结果

| 项 | 整改前 | 整改后 |
|---|---:|---:|
| `BRACE_SAME_LINE`（左大括号另起一行） | 409 | 0 |
| `INLINE_NO_BRACE`（语句体无 `{}`） | 3 | 0 |
| `ELSE_IF_SEPARATE`（`}` 与 `else if` 分行） | 2 | 0 |
| 合计 | **414**（涉及 30 个源码文件） | **0** |

- 批量修复只增删空白与 `{}`；已比对修复前后 token：除 `core/tool.cpp:470` 一处行尾注释与新增 `{` 的相对位置调整外，其余文件仅空白差异，注释内容未丢失。
- 修复后验证：`cmake --build --preset build-debug-local` 成功（basic/core/package/stdtool/demo/smoke_test 全部目标）；`agv_smoke_test_d.exe` 通过，0 个 `[FAIL]` 用例。
- 第 3 节的 §8.2 条目（含 `smoke_test.cpp:306-308`）已随本轮整改全部解决。

## 7. 二次全盘审查（类型改名后，同日复核）

### 7.1 范围与基线

| 项 | 内容 |
|---|---|
| 触发 | 类型改名（9 组旧名 removal）后用户要求立即全盘审查 |
| 代码基线 | `7e1a82b` + 未提交改名（35 文件：25 源码、10 文档；174 增 / 174 删） |
| 规模 | `source/agile_vision/` 105 个文件（`.h` 57、`.hpp` 12、`.cpp` 36），11,173 行 |
| 方式 | 机械门禁 + 补充脚本扫描 + 三路逐文件人工复核 + 与第 3/6 节问题存留比对 |
| 门禁 | `style_check.py` 0 违规（与上一轮一致） |

### 7.2 门禁盲区的新发现（须优先修）

上一轮 §8.2 专项整改把 414 处清零，但 `control_headers()` 的正则只匹配**行首**为 `else` 的写法，漏掉了 `}else` 同行形态。本轮逐文件复核 + 脚本确认 **`}else` + 下一行单独 `{` 共 33 处**（含 `}else if constexpr`），分布在：

```
basic/portable_stream.h:147,151,154,157,161,166,187,196,206（9）
geometry/vec_proxy.hpp:74,80,84,88,129,139,143,147,159（9）
core/data_buffer.cpp:77,82,140,158,168（5）
core/global_variable.cpp:59,63,67,100,107,114（6）
core/directed_graph.hpp:253,285（2）
basic/string_proxy.cpp:344（1）
smoke_test/smoke_test.cpp:66（1）
```

这与 §8.2「左大括号与关键词同一行」直接冲突，且 `}else` 形态正例在规范 §8.2 中明确给出，属**确定违规**。建议把 `style_check.control_headers()` 的正则从「行首匹配」改为「匹配行内最后的关键字」，并在改写器中同步；`portable_stream.h` 的 `}else if constexpr` 需一起覆盖。

其余门禁盲区：`core/directed_graph.hpp:335,347` 的 `) {` 多余空格 2 处（§8.1）；`core/serialization_frame.h:73-75` 的裸 `|` 行尾跨行 3 处（§8.7，上一轮提到但仍在）。

### 7.3 类型改名专项结论

| 检查项 | 结论 |
|---|---|
| 源码旧名残留 | `agile_vision_byte`/`agile_vision_time_t`/`AgvBytes`/`AgvString`/`AgvPinMetaC`/`ConsAgvBytePtr`/`AgvMultiBytes`/`AgvMultiString` 在源码中 **0 命中** |
| 新名冲突 | `Byte`/`Time`/`Bytes`/`String`/`MultiBytes`/`MultiString`/`ConsBytePtr`/`PinMetaC` 定义唯一，均在 `agv` 命名空间；未与标准库/第三方冲突 |
| C ABI 布局 | `PinMetaC`/`ToolMetaC` 字段类型与顺序未变，仅类型名变化，布局不受影响；导出函数为 C++ 链接，符号名不变 |
| **install 产物滞后** | `install/include/` 下 **11 个头文件仍是旧名**（`basic/basic_typedef.h`、`core/data_buffer.h`、`core/data_spec.h`、`core/global_variable.h`、`core/procedure.h`、`core/process.h`、`core/prop_pin.h`、`core/relationship_network.h`、`core/solution.h`、`core/tool.h`、`core/tool_pin.h`）。外部消费者引用已安装头时仍能看到旧名，需重新 `cmake --install` 同步 |
| 命名遗留 | `Bytes`/`MultiBytes`/`MultiString` 容器别名缺 `List` 后缀（§6.3）；建议连同 `ByteVec` 一并决策是否以领域名豁免 |

### 7.4 本轮问题汇总（相对第 3 节的变化）

| 类别 | 本轮状态 | 说明 |
|---|---|---|
| §8.2 常见形态（409 + 3 + 2） | **已修复，0** | 第 6 节整改有效；Debug 构建与冒烟测试通过 |
| §8.2 `}else` + 换行 `{` | **新发现 33 处** | 见 7.2，须扩门禁后二次修复 |
| §3.1 `.hpp` guard `_h__` | **仍在，12 个** | 三路复核一致；上一轮报告写「全部 12 个」准确 |
| §3.1 guard 路径前缀 | **仍在，约 69 个** | 全库一致但与规范文本冲突，需决策豁免或批量改 |
| §4 MIT 头缺 `Creator` | **仍在，全部 105 文件** | 其中 `core/directed_graph.hpp:2` 仍写 `Ratel is a application framework`，`core/*.h` 多处拼 `AgileVison` |
| §6 命名 | **仍在，约 35 处** | `core_typedef.h:81` `wkid_list`、`engine.h:88-89` `*TableType`、`directed_graph.hpp:75-78`、`stdtool/*.h` 与 `test/test_solution.cpp` 的 `PK_*` PinKey 常量、`test_solution.cpp:44-49` 匈牙利变量、`Test_Solution()` 下划线 |
| §6.1 普通函数口径变更 | **新增冲突** | 工作树 `CODING_STANDARD.md:120` 已把「普通函数」从 camelCase 改为 PascalCase，但全库自由函数（`WriteU8`/`ReadU8`、`findTerminator`、`Check`、`ObtainPinObject`、`HostEngine` 等）仍 camelCase；**需先确认规范口径再批量改**，否则会与上一轮「函数 camelCase」结论矛盾 |
| §7 枚举 | **仍在，1 处** | `core/global_variable.h:43-49` `GlobalVariable::DataType` 朴素枚举 `DT_*`（不跨 C 边界） |
| §8.5 参数列表 | **仍在，约 48 处** | `smoke_test.cpp` 31 处短参数折行；其余含 lambda 未展开（engine/data_buffer/tool_factory/process/output_pin/solution/process_manager/thread_pool/string_proxy 等） |
| §8.7 二元操作符 | **仍在 3 处** | `serialization_frame.h:73-75` |
| §9 裸 new/delete | **仍在 4 处** | `solution.cpp:47`、`directed_graph.hpp:152,171`、`geometry/default_creator.hpp:51`（另有 `vec_proxy.hpp:132` 疑似） |
| §12 日志上下文 | **仍在约 40 处** | `data_buffer.cpp` 最多（20+），另 `core/tool.cpp`、`process.cpp`、`process_runner.cpp`、`procedure.cpp`、`stdtool/*` 等 |
| §12 异常流程控制 | **仍在 4 处** | `dynamic_library_loader.cpp:34,84,118`、`geometry/array_x.hpp:95` |
| §13 并发 | **仍在 6 处** | `data_buffer.cpp` 5 个 const getter 无锁读 + `getAllBytesValues()` 返回内部容器引用；`log_service.cpp:45-53` 全局 logger 无锁 |
| §1 注释语言 | **仍在约 12 处** | `core_typedef.h:79-80`、`data_spec.h:58`、`engine.cpp:40,167`、`procedure.cpp:43`、`tool.cpp:412,561`、`string_proxy.h:94`、`wait_process_tool.h:37` 等英文注释 |
| §3.2 包含顺序 | **仍在 12 处** | `data_buffer.cpp`、`engine.cpp`、`global_variable.cpp`、`process.cpp`、`solution.cpp`、`relationship_network.cpp`、`procedure.cpp`、`stdtool/*`、`smoke_test.cpp` 等 |

### 7.5 整改建议（本轮补充，按优先级）

1. **先补门禁再修代码**：把 `}else` 同行形态纳入 `control_headers()` 判定，改写器同步复用；再加上 §8.1 `) {` 与 §8.7 裸 `|` 行尾，避免「0 违规但仍有同类违规」再次出现。
2. **同步 install 产物**：改名后重新 `cmake --install build/vs2022-local --config Debug|Release`，确认已安装头不再含旧名。
3. **确认 §6.1 普通函数口径**：工作树已改为 PascalCase，需明确是否豁免测试/内部自由函数；未决策前不要批量改名。
4. **决策系统性问题**：guard 前缀（69）与 `.hpp` 后缀（12）、MIT 头 `Creator`（105）三选一——批量改、声明历史豁免、或更新规范文本。
5. 其余人工改写项（无锁读、裸 `new/delete`、异常流程控制、日志上下文、含 lambda 参数列表）沿用第 4 节优先级。

### 7.6 本轮验证

- 本轮全程只读，**未修改任何源码**；三路复核 + 脚本验证结论一致。
- 上一轮改名后的构建与冒烟测试结果（`cmake --build --preset build-debug-local` 成功、`agv_smoke_test_d.exe` 0 失败）仍有效；本轮 §7.2 的 33 处为格式问题，已于第 9 节修复并重跑门禁、构建与冒烟测试。

## 8. §6.1 普通函数命名专项补查与修复（同日追加）

### 8.1 漏检原因

用户指出 `readU8` 一类函数违反 §6.1「普通函数 PascalCase」。核查确认违规成立，漏检有三个叠加原因：

1. **规范刚变更**：§6.1 的「成员函数 camelCase / 普通函数 PascalCase」拆分是工作树未提交改动；上一轮审查时规范仍为「成员函数/普通函数均 camelCase」，`writeU8`/`readU8` 当时合规。
2. **检查器无此规则**：`style_check.py` 命名检查只覆盖禁 `typedef`、`enum class` 成员 `k` 前缀、`constexpr` 常量 `k` 前缀三类，**没有普通函数名检查**。
3. **审查口径沿用旧规范**：三路复核提示词沿用「函数 camelCase」，复核者发现规范文本已变但只标为「口径冲突/需确认」，未作为确定违规报出。

### 8.2 检查器补丁

`tools/style_check.py` 新增：

- `free_function_names(lines)`：以 class/struct 体深度追踪区分**命名空间/全局作用域的自由函数**与成员函数；排除 `if constexpr(...)`、`return f(...)` 等误报形态（`_FUNC_SKIP_NAMES`）。
- 规则 `FREE_FUNC_NAME`：自由函数名首字母未大写即报违规。
- 检查器与改写器共用同一判定函数，避免判定漂移。

### 8.3 修复结果

- 全盘检出 **68 处**违规、63 个唯一函数名；用户确认按 §6.1 全量修复（含 2 个 `AGV_CORE_API` 导出函数）。
- 批量替换覆盖 **26 个文件、447 处引用**（含声明、调用点、文档与 `install/include` 已安装头）；`writeU8 → WriteU8`、`check → Check`、`testLineRoundTrip → TestLineRoundTrip`、`isToolAbiVersionSupported → IsToolAbiVersionSupported` 等。
- 替换采用 `\b` 词边界且先确认全部出现在代码中（无字符串/注释冲突），未误改成员函数。
- **破坏性提醒**：`IsToolAbiVersionSupported` / `CopyToolMetadata` 两个导出函数链接符号已变化，外部调用方需同步改新名；`install/include` 已同步，重新执行 `cmake --install` 会覆盖为源码新名。

### 8.4 验证

- `python tools/style_check.py source/agile_vision`：**0 违规**（`FREE_FUNC_NAME` 0 残留）。
- 旧函数名源码与 install 产物：**0 残留**。
- `cmake --build --preset build-debug-local`：**成功**（basic/core/package/stdtool/demo/smoke_test 全部目标）。
- `agv_smoke_test_d.exe`：**SMOKE TEST PASSED**，0 个 `[FAIL]`。

## 9. §8.2 漏检根因与二次修复（同日追加）

### 9.1 问题与根因

用户指出 §8.2 仍大量违规（尤其 `else if`）。复核确认：第 7.2 节虽已列出 33 处，但**未实际修复**，且检查器在扩展 `FREE_FUNC_NAME` 后仍报 0 违规，属门禁假阴性。

根因定位在 `style_check.control_headers()`：三处 `re.match` 均从**行首**匹配控制关键字（`\s*else\s+if`、`\s*(if|for|while|switch)`、`\s*else`），而 §8.2 正例形态 `}else if(...){` / `}else{` 的行首是 `}`，导致这类控制头**完全不被识别**。第 6 节的 414 处修复只覆盖了行首形态，`}else` 同类违规全部漏网。

### 9.2 全形态独立扫描结果

| 形态 | 数量 | 判定 |
|---|---:|---|
| `}else if(...)` / `}else` 后 `{` 另起一行 | 33（`else if` 13 + `else` 20） | **确定违规**，已修 |
| `) {` 多余空格（§8.1） | 2（`directed_graph.hpp:335,347`） | **确定违规**，已修 |
| 单行语句体无 `{}` | 1（`output_pin.cpp:42`） | **误报**：`find_if` 多行 lambda 被正则截断，实际有 `{}` |

33 处分布：

```
basic/portable_stream.h:147,151,154,157,161,166,187,196,206（9）
geometry/vec_proxy.hpp:74,80,84,88,129,139,143,147,159（9）
core/global_variable.cpp:59,63,67,100,107,114（6）
core/data_buffer.cpp:77,82,140,158,168（5）
core/directed_graph.hpp:253,285（2）
basic/string_proxy.cpp:344（1）
smoke_test/smoke_test.cpp:66（1）
```

### 9.3 检查器修复（与改写器共用判定）

- `control_headers()` 三处正则改为 `re.match(r'\s*\}?\s*...')`，允许行首为 `}`，覆盖 `}else` 与 `}else if` 形态。
- 修改后检查器从「33 处漏报」变为准确报出 33 处 `BRACE_SAME_LINE`；`style_fix_braces.py` 因共用 `control_headers()` 判定，无需改动即自动获得修复能力。
- 副本试跑 → token 比对：`portable_stream.h`/`vec_proxy.hpp`/`data_buffer.cpp` 去大括号后 token 完全一致、大括号数量不变，确认仅上提 `{`、无语义变化。

### 9.4 修复与验证

| 项 | 修复前 | 修复后 |
|---|---:|---:|
| `}else` / `}else if` 左大括号换行 | 33（7 文件） | 0 |
| `) {` 多余空格 | 2 | 0 |
| 门禁总计 | 33 | **0** |

- Debug 构建：**成功**（全部目标）；`agv_smoke_test_d.exe`：**SMOKE TEST PASSED**，0 个 `[FAIL]`。
- 教训：检查器正则从「行首」匹配控制关键字时，凡是 `}` 与关键词同行的合规正例形态都会成为盲区；审查必须覆盖规范中的**正例与反例两种形态**，不能只跑门禁看 0 违规就下结论。

---

## 10. 全盘严格审查与整改（2026-11-30）

### 10.1 概况

- 代码库已演进至 **110 个源码文件 / 13,617 行**，新增 `sample_tool` 插件模块与 `execution_scope` / `topology_codec` / 控制流工具等；工作树含 2 个未提交改动（`thread_pool.cpp`、`engine.cpp` 的变量改名与格式修正，方向合规，未覆盖）。
- 方法：① 完整重读 `CODING_STANDARD.md` 全文；② 三路人工逐文件语义复核；③ **独立于 `style_check.py` 的全形态扫描脚本**交叉验证（不复用检查器判定，专查门禁盲区）。
- 门禁初值：0 违规；但独立扫描与人工复核共同证实这仍是**假阴性**——存在门禁未覆盖的违规。

### 10.2 关键发现：自由函数命名判定器的系统性假阴性

- `free_function_names()` 中的 `':' not in s.split('(')[0]` 本意是排除 `类名::方法名(...)` 类外定义，却**误伤所有返回类型含 `::` 的自由函数**（`std::string foo()`、`std::shared_ptr<T> foo()` 等），导致这类 camelCase 自由函数长期漏检。
- 修复判定：改为「`::` 必须紧邻函数名之前才算成员定义」；并排除以 `:` 开头的构造函数初始化列表续行（避免 `: iid_(iid)` 被误判为函数）。
- 修复后门禁准确暴露 **6 个漏检的 camelCase 自由函数**：`createDefaultLogger`、`multiBytesToUnicode`、`unicodeToMultiBytes`、`convertNumberToString`、`findTerminator`、`getLastErrorMsg`。

### 10.3 本轮修复清单（全部完成）

| 条款 | 问题 | 数量 | 处理 |
|---|---|---:|---|
| §6.1 | camelCase 自由函数 | 6（判定器漏检） | 改 PascalCase，19 处引用 |
| §8.1 | `} else{` 大括号与关键字间空格 | 3 | 改 `}else{` |
| §3.2 | `.cpp` 自身头未置首 / 包含顺序 | 5 | 自身头提前、跨模块完整路径按字母序、标准库置后 |
| §8.3 | `TestTool` 构造函数位于 public 域开头 | 1 | 移至 public 域末尾 |
| §8.5 | 含 lambda 参数未按一参一行展开 | 12 | 全部展开，`)` 独占一行 |
| §8.5 | `Check(cond,\n "msg")` 短参数折行可单行 | 39 | 合并单行（合并后 ≤160 列） |
| §8.5 | 续行对齐左括号 / 超宽 Check 折行 | 4 | 改为「首参数另起一行 + 续行缩进 +4」 |
| §8.5 | `static_assert(cond,\n "msg")` 可单行 | 2 | 合并单行 |
| §8.5 | `FormatMessageA` 7 参数对齐左括号 | 1 | 一参一行 + 续行 +4，清理行尾空格 |
| 缺陷 | 日志拼写 `interger` | 2 | 改 `integer` |

### 10.4 门禁扩充（检查与改写共用判定）

- `style_check.py` 新增两条规则：
  - `SPACE_BRACE_ELSE`（§8.1）：`}` 与 `else` 之间不得有空格。
  - `ALIGN_CONTINUATION`（§8.5）：参数续行须为「语句缩进 +4」，不得对齐左括号。
- 两条规则经正例/反例验证：能检出违规、对规范形态无误报。
- 修复 `free_function_names()` 判定器（见 10.2），消除命名规则的长期假阴性。

### 10.5 验证结果

| 项 | 结果 |
|---|---|
| 机械门禁 `style_check.py` | **0 违规** |
| 独立全形态复扫（else 空格 / 续行对齐 / camel 自由函数 / 无大括号 / `) {`） | **全部 0** |
| Debug 构建 | **成功**，0 错误 **0 警告**（全部目标含 sample_tool 两个插件） |
| 冒烟测试 | **SMOKE TEST PASSED**，0 `[FAIL]` |
| ctest | **1/1 Passed** |

### 10.6 未处理项（需团队决策，非本轮盲目批量改动）

以下为全库一致的历史系统性形态，前几节已记录，本轮不动以免引入回归：

- **§3.1 guard 宏前缀**：71 个头文件用 `__agile_vision_<模块>_<文件>_h__` 而非规范字面要求的 `__<文件名>_h__`；**§4 MIT 头缺 `Creator:`** 字段（全库）。属"全库一致但与规范文本冲突"，须先决策批量改名或规范豁免。
- **§12 日志上下文**：约 44 处 `AGV_LOG_ERROR/WARN` 消息无 `{}` 占位符。多数为无参数可用的固定消息（如 "unsupported platform"、"unknown exception"），日志 pattern 已含文件名/行号/函数名；盲目加占位符反而降低质量，须逐条按语义判断。
- **§12 异常做流程控制**：`dynamic_library_loader.cpp`、`array_x.hpp` 的历史用法；**§9 裸 `new/delete`**：链表节点、工厂自定义删除器、C ABI 插件工厂，均属规范明确例外，保留。

---

## 11. 全局 / 静态变量命名专项审查（2026-11-30 晚）

### 11.1 规范更新与口径确认

- `CODING_STANDARD.md` §6.2 新增：全局变量用 `g_` 前缀，静态变量（含匿名命名空间定义）用 `st_` 前缀。
- 该条与 §6.1「全局/局部变量 snake_case」存在字面冲突。经确认口径：**前缀后主体按 §6.2 示例使用 PascalCase**（`g_IsGlobalVar` / `st_IsStaticVar`），§16 清单已注明本条对全局/静态变量优先于表格描述。
- 静态常量口径：`static constexpr` 保留 `k` 前缀（§6.1）；`inline static const` 等非 constexpr 静态数据成员改用 `st_` 前缀。

### 11.2 评审清单与机械检查同步

- §16 评审清单新增 1 条（前缀 + 主体大小写 + constexpr 例外）。
- `tools/style_check.py` 新增 `variable_declarations(lines)` 与规则 `GLOBAL_STATIC_VAR_PREFIX` / `GLOBAL_STATIC_VAR_CASE`，覆盖命名空间变量、匿名命名空间变量、类静态数据成员；函数体局部变量与 `static constexpr` 不报。
- 首轮跑出门禁自身三类盲区，均已修复后才开始改代码：
  1. `{` 独占一行（`namespace` / `class` 换行书写）时作用域误判 → 回看上一非空行判块类型；
  2. `concept X = ...;` 被误判为变量 → 加入跳过前缀；
  3. 跨行数组初始化 `const Meta kPins[] = {` 漏检 → 支持 `= {` 结尾的声明行与 `name[]` 形态。
- 修复后门禁报 **23 处**，与独立逐文件盘点结果逐条一致（并补齐了检查器漏掉的 4 处跨行数组）。

### 11.3 违规分布与整改

| 作用域类别 | 数量 | 典型改名 |
|---|---:|---|
| 具名命名空间全局变量 | 1 | `gLogger_` → `g_Logger`（`basic/log_service.cpp`） |
| 匿名命名空间变量 | 12 | `gIsPoolWorker` → `st_IsPoolWorker`、`g_failures` → `st_Failures`、`kPluginPins/kPluginProperties/kPluginDefaults/kPluginMeta` → `st_Plugin*`、`test_solution.cpp` 6 个 → `st_*` |
| 类静态数据成员 | 10 | `kStatusPinKey` → `st_StatusPinKey`、`PK_I_/PK_O_/PK_P_*` → `st_*`（condition / loop / string / wait 四个工具） |

- 合计 **23 个变量定义、15 个文件**；全部引用点同步替换（词边界匹配），字符串字面量中的属性名（如 `"ProcessIIDList"`）保持不变，`plugin_entry.cpp` 注释中的旧名一并更新。
- 不同类同名 `st_ProcessIIDList`（`StringProcessTool` / `WaitProcessTool`）初始化值相同、作用域独立，不构成冲突。

### 11.4 验证结果

| 项 | 结果 |
|---|---|
| 机械门禁 `style_check.py` | **0 违规** |
| 独立逐文件复核（复查改名后全库） | **0 违规、0 旧名残留、引用一致** |
| `git diff --check` | **0**（另清理了规范更新带入的 3 处尾随空格） |
| Debug 构建 | **成功**，0 错误 0 警告（含两个 sample_tool 插件） |
| 冒烟测试 | **SMOKE TEST PASSED**，0 `[FAIL]` |
| ctest | **1/1 Passed** |

### 11.5 遗留说明

第 10.6 节的系统性问题（guard 前缀 / `.hpp` 后缀、MIT 头 `Creator:`、日志上下文、异常与裸 `new/delete` 例外）本轮未处理，结论不变。另需注意：§6.2 示例的 PascalCase 主体与 §6.1 表格的 snake_case 仍有字面矛盾，目前只在 §16 清单注明优先级，**规范正文尚未同步修订**，建议后续由规范维护者统一表述。

---

## 12. 第 6 节再次修正后的全盘复核（2026-12-01）

### 12.1 规范变化（覆盖第 11 节口径）

| 条款 | 旧文本 | 新文本 | 影响 |
|---|---|---|---|
| §6.1 | 编译期常量、静态 constexpr → `k` | **静态常量（包括 const / constexpr）→ `k` 前缀 + PascalCase** | 上一轮改成 `st_` 的 `inline static const` 成员、匿名命名空间 `const` 数组/PinKey 全部改回 `k` |
| §6.2 | `g_` / `st_` 前缀，示例 `g_IsGlobalVar` / `st_IsStaticVar` | **`g` / `st` 前缀，示例 `gIsGlobalVar` / `stIsStaticVar`**；静态变量明确排除静态常量（归 §6.1），匿名命名空间仍用 `st` | 上一轮 `g_` / `st_` 前缀全部去掉下划线 |

用户跳过了本轮口径确认询问，按「最新规范文本 + 示例优先」执行（与上一轮用户选择「照 §6.2 示例」的偏好一致）；§16 清单条目同步改写。

### 12.2 检查器修正（先验证判定，再改代码）

- `style_check.py`：`_declared_variable()` 增加 `const` 判定，新增 `_is_const_object()` 区分「变量本身 const」与「仅 pointee const」（`const char* key` 是 POD 成员，不是静态常量）。
- 期望前缀策略：静态常量（const / constexpr）→ `k`；非 const 全局 → `g`；非 const 静态（含匿名命名空间、类静态数据成员）→ `st`；主体均要求 PascalCase。
- `CONSTEXPR_NAME` 规则与 `variable_declarations` 去重，避免同一行重复报告。
- 首轮因 `const char* key` 误报 9 处（`core/tool_metadata.h`），修正判定后门禁准确报出 **23 处**，与上一轮 23 个变量一一对应。

### 12.3 整改清单

| 类别 | 数量 | 典型改名 |
|---|---:|---|
| 非 const 全局 / 静态变量 | 6 | `g_Logger`→`gLogger`、`st_IsPoolWorker`→`stIsPoolWorker`、`st_Failures`→`stFailures`、`st_ToolFactory`→`stToolFactory`、`st_LocalImage2dClsId`→`stLocalImage2dClsId`、`st_ExecDir`→`stExecDir` |
| 静态常量（const / constexpr） | 17 | `st_StatusPinKey`→`kStatusPinKey`、`st_Plugin*`→`kPlugin*`、`st_Condition`→`kCondition`、`st_WhileCondition`/`st_IterationIndex`/`st_MaxIterations`→`k*`、`st_ProcessIIDList` 等→`k*`、`st_ImagePath`/`st_DirType`/`st_ImageData`→`k*` |

- 共 **23 个变量、15 个文件**；词边界替换并同步全部引用点，字符串字面量（如 `"ProcessIIDList"`）保持原值，注释中旧名同步更新。

### 12.4 验证结果

| 项 | 结果 |
|---|---|
| 机械门禁 `style_check.py` | **0 违规** |
| `g_` / `st_` 旧前缀残留 | **0** |
| 独立逐文件复核 | **0 违规、0 残留、引用一致**（含独占 `{`、跨行数组、条件编译块） |
| Debug 构建 | **成功**，0 错误 0 警告（含两个 sample_tool 插件） |
| 冒烟测试 | **SMOKE TEST PASSED**，0 `[FAIL]` |
| ctest | **1/1 Passed** |
| `git diff --check` | **0**（再次清理规范文件 3 处尾随空格） |

### 12.5 遗留说明

- §6.1 表格仍写「全局/局部变量 snake_case」，与 §6.2 示例的 PascalCase 主体字面冲突；§16 清单已注明优先，但**规范正文尚未修订**，需规范维护者统一。**（已于第 13 节修订完成，此条关闭）**
- §6.2 文字写「用 `g` 作为前缀」、示例 `gIsGlobalVar`，两者一致无下划线；`st` 文字与示例亦一致。本轮据此执行。
- 第 10.6 节记录的系统性问题（guard 前缀、MIT 头 `Creator:`、日志上下文、异常与裸 `new/delete` 例外）结论不变。
- 本轮改动**未提交**。

## 13. §6.1 表格同步后的复核（2026-12-01）

### 13.1 规范变化

用户更新 §6.1 表格，把上一轮只在 §16 清单注明的优先级写进正文：

| 旧文本 | 新文本 |
|---|---|
| 全局/局部变量 `snake_case` | 拆分为「局部变量 `snake_case`」+「全局变量 `g` 前缀 + PascalCase `gIsGlobalVar`」+「静态变量 `st` 前缀 + PascalCase `stIsStaticVar`」 |
| 编译期常量、静态 `constexpr` → `k` | 编译期常量（constexpr）、静态常量（包括 const）→ `k` 前缀 + PascalCase |

至此 §6.1 表格与 §16 清单、检查器判定口径完全一致，上一轮 §12.5 记录的「表格 snake_case 与示例 PascalCase 字面冲突」**已关闭**。

### 13.2 本轮动作

- §16 清单条目删除过期的「本条对全局/静态变量优先于表格中的 snake_case 描述」括注，改为直接引用 §6.1 表格。
- 清理规范文件随编辑重新带入的 3 处尾随空格（§8.1）。
- `tools/style_check.py` 判定与注释已在上轮对齐新口径，本轮无需改动。
- 源码口径未变：第 12 节整改后的 23 个变量命名继续有效，未再改动业务代码。

### 13.3 验证结果

| 项 | 结果 |
|---|---|
| 机械门禁 `style_check.py` | **0 违规** |
| `g_` / `st_` 旧形态残留 | **0** |
| 独立逐文件复核（109 个 `.h/.hpp/.cpp`） | **0 违规、0 残留**；1 个 `gLogger`、5 个非 const `st*`、17 个 `k*` 静态常量全部符合；`const char* key` 等 pointee const 结构体成员正确排除；局部变量保持 snake_case 未误判 |
| Debug 构建 | **成功**，0 错误 0 警告 |
| 冒烟测试 | **SMOKE TEST PASSED** |
| ctest | **1/1 Passed** |
| `git diff --check` | **0** |

### 13.4 遗留说明

- 第 10.6 节系统性问题（guard 前缀、MIT 头 `Creator:`、日志上下文、异常与裸 `new/delete` 例外）结论不变。
- 本轮改动**未提交**。

## 14. 全盘审查：中文字符串规则 + 新增模块（2026-12-09）

### 14.1 背景与规范变化

- §1 / §16 清单更新：UI 可见字符串使用英文源文并经 `tr()` / `qsTr()` 处理，**禁止代码中出现中文字符串**；注释解释性文字可使用中文。
- 代码库自上次审查新增 `agv_studio`（Qt/QML 工作台）与 `agv_toolbox`（工具插件系统）两大模块；此前门禁仅覆盖 `agile_vision`。
- 工作树存在用户未提交改动（`studio_toolbox` → `agv_tool_plugin_manager` 重构），本轮全程保留。

### 14.2 检查器扩展与盲区修正

- `style_check.py` 新增 `chinese_string_literals()`：状态机提取字符串字面量中的中文，排除 `//` 与 `/* */` 注释。
- 新增 `STRING_CHINESE` 规则，C++（源码英文 + `tr()`）与 QML（`qsTr()`）分派处理；`main()` 纳入 `.qml` 文件遍历。
- **首版状态机两处 bug 已修**：① 字符串闭合判断 `j < size` 写反（应为 `j >= size`），导致一行内第二个及以后的中文字符串漏检（门禁 182 vs 实际 361）；② 逐行调用丢失跨行状态，改为整文件一次性检测后按行号索引。修正后门禁报 **361 处**，与独立扫描完全一致。
- 教训延续：门禁 0 违规不等于无违规；新增规则必须先用独立扫描交叉验证判定器。

### 14.3 整改清单

| 类别 | 数量 | 处理方式 |
|---|---:|---|
| QML UI 文案（14 个 `.qml`） | 约 160 处 | 英文源文 + `qsTr()`；状态比较值（如 `runState === "Stopped"`）只换英文不包裹 |
| C++ UI 文案（`studio_controller.cpp` / `.h`） | 51 处 | `QStringLiteral("中文")` → `tr("English")`（StudioController 为 QObject） |
| 持久化数据 / schema / 引脚 / 默认值（5 个 C++ 文件） | 约 150 处 | 只换英文源文，不套 `tr()`（避免 QString 破坏 `std::string` 类型与存盘格式） |

- 共 **293 个唯一字符串 / 361 处 / 19 个文件**；映射逐字校验，0 缺失。
- `tr()` 迁移曾引入多余右括号（`QStringLiteral(` 删除但闭合 `)` 残留），已按括号配对修复；`.arg()` 链闭合同步校正，最终全库括号平衡。
- 行宽修复 3 处：`studio_schema.cpp` 超长 `MakeSelect` 按 §8.5 一参一行展开；`PropertyPanel.qml` 三元拆为具名中间量（§8.7 禁止三元断行）；`AgvIcon.qml` 超长 SVG path 拆为两段具名属性（§8.6）。

### 14.4 验证结果

| 项 | 结果 |
|---|---|
| 机械门禁（三大模块） | agile_vision / agv_studio / agv_toolbox 均 **0 违规** |
| 独立中文字符串残留扫描 | **0**（自建状态机，区分注释与字面量） |
| 状态比较一致性 | `runState` 的 C++ 赋值与 QML 比较均为英文，两端一致 |
| 跨语言语义 | 引脚英文 key（`"out"`/`"img"` 等）未误改；`%1` 占位符保留；选项值与默认值匹配 |
| 用户未提交改动 | `agv_tool_plugin_manager` 重构 5 处改动完整保留 |
| Debug 构建 | **成功**，含 QML qmlcache 编译，0 错误 |
| 冒烟测试 / ctest | **SMOKE TEST PASSED** / **1/1 Passed** |
| `git diff --check` | **0**（另清理规范文件 3 处尾随空格） |

### 14.5 遗留说明

- 未生成 `.ts` 翻译文件（按用户选择：源码走 `tr()`/`qsTr()`，暂不建翻译目录）；后续需要多语言时再补 lupdate/lrelease 配置。
- 第 10.6 节系统性问题结论不变。本轮改动**未提交**。

## 15. 补建 Qt 翻译机制，界面默认中文（2026-12-09）

### 15.1 背景

第 14 节按规范把源码中文字符串改为英文源文 + `tr()`/`qsTr()`，但当时未建翻译文件，导致界面默认显示英文。用户要求补上翻译文件、界面默认显示中文。

### 15.2 翻译机制落地

| 项 | 实现 |
|---|---|
| 翻译源文件 | `source/agv_studio/i18n/agv_studio_zh_CN.ts`（300 条译文 × 34 个 context：QML 各文件名 + `StudioController`） |
| 编译 | CMake `find_package(Qt6 ... LinguistTools)` + `qt_add_translation()` 生成 `.qm`，`qt_add_resources()` 以 `:/i18n` 前缀编入可执行文件（设置 `QT_RESOURCE_ALIAS` 避免绝对路径报错） |
| 运行时加载 | `main.cpp` 在 `QGuiApplication` 后安装 `QTranslator`，无条件加载中文 `.qm`；自检路径不受影响 |
| 映射来源 | 从工作树 diff 逐行对齐提取上一轮的「中文原文 → 英文源文」映射（281 条），手工补齐 `Basic/Advanced/Communication`、判定表达式选项、插件工具名与分类、2 处第 14 节遗漏的静态文案 |

### 15.3 界面显示层补齐

持久化数据（schema 标签、工具名、节点名、下拉值）存盘保持英文，仅在显示层接动态 `qsTr()`：

- `ParamFieldView.qml` 字段标签、`StyledCombo.qml` 当前值与选项、`ToolboxPanel.qml` 工具名/分组、`FlowCanvasPanel.qml` 节点名、`PropertyPanel.qml` 与 `ToolImageTab.qml` 标题名。
- 补 `FlowCanvasPanel.qml` 的 `SCHEME LEVEL · NO FLOW SELECTED`、`SchemeProps.qml` 的 `PLC IP · Server` 两处遗漏静态文案的 `qsTr()`。
- 下拉选项值（如 `Continuous Run`）与 `FlowMeta.mode` 默认值两端仍为英文，选中后存盘一致，仅显示层翻译为中文。

### 15.4 验证

| 项 | 结果 |
|---|---|
| 翻译加载 | 运行日志 `[i18n] zh_CN loaded=1` |
| 界面截图 | 菜单、工具栏、工具箱工具名/分组、画布节点名、属性字段标签、下拉值全部中文；仅产品名/状态标识/引脚 key 保留英文（预期） |
| 自检 / 冒烟 / ctest | `--selftest` PASS / SMOKE TEST PASSED / 1/1 Passed |
| 三大模块门禁 | 均 0 违规 |
| Debug 构建 / `git diff --check` | 成功 / 0 |

### 15.5 说明

- `.qm` 为构建产物，只保留 `.ts` 在源码树；`qt_add_translation` 在 build 目录生成 `.qm` 并编入资源。
- 为覆盖 QML `qsTr()` 与 C++ `tr()` 的 context 差异，`.ts` 在每个 context 写入全量译文（体积略大，功能稳妥）；后续可用 lupdate 精确提取缩小体积。
- 本轮改动**未提交**。
