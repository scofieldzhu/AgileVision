# stdtool 模块

标准工具集，命名空间 `agv::stdtool`，编译为 `agile_vision.stdtool` SHARED 库，PUBLIC 依赖 basic + core。导出宏 `AGV_STDTOOL_API`。

> 重要：本模块中**5 个工具类有实际实现**，其余 2 个（`AsyncProcess`、`SyncProcedureTool`）仍为只有 MIT 许可证头的占位文件（无任何类定义），不可视为可用功能。

## 已实现类

### StringProcessTool（`string_process_tool.h/.cpp`）

继承 `agv::core::Tool`，字符串触发器。

| 项 | 内容 |
| --- | --- |
| GUID | `6A571A8E-4C5B-4500-A5E7-6CB506DB1BDF` |
| 构造 | 输入 Pin `ReferenceString`（SingleString）；属性 `ProcessIIDList`、`TriggerStringList`、`TriggerModeList`（均为动态数组）；子过程按 `ProcessIIDList` 里的 iid 引用所在 Process 的子图 |
| 功能 | 读取 `ReferenceString`，与 `TriggerStringList` 逐项匹配；命中后按 `TriggerModeList` 决定以同步（`Engine::syncRunProcess`）或异步（`Engine::commit`，work_id 写回 process 上下文）方式运行 `process_iid_list` 指定流程 |
| 校验 | 三个列表长度一致性校验，失败记日志 |

### WaitProcessTool（`wait_process_tool.h/.cpp`）

继承 `agv::core::Tool`，阻塞等待异步过程结束。

| 项 | 内容 |
| --- | --- |
| GUID | `70eec671-9f3c-4b15-ad7a-c38b44c4c7da` |
| 构造 | 属性 Pin `PK_P_ProcessIIDList`（string 动态数组）、`PK_P_MaxWaitTimeSeconds`（SingleFloat，默认 2.0 秒） |
| 功能 | 校验列表非空且不含自身 iid；对每个 iid 经 `findMutableChildProcess` 定位进程，`Engine::get` 取 work_id（`kNullId` 视为已完成跳过），`Engine::wait(wid, 毫秒超时)` 等待；超时记 `AGV_LOG_ERROR` 并返回 false |

### BreakTool（`break_tool.h/.cpp`）

请求跳出最近一层 `LoopProcessTool`。

| 项 | 内容 |
| --- | --- |
| GUID | `break-tool` |
| 构造 | 无自定义引脚或属性（仅继承 Status） |
| 功能 | 检查 `scope.loop`，非空则 `requestBreak()`；不在循环内时记警告并返回 false（Status=3） |
| 语义 | 只影响最近一层循环；嵌套循环由每层各自的 `LoopControl` 隔离 |

### LoopProcessTool（`loop_process_tool.h/.cpp`）

重复执行第一个子过程。

| 项 | 内容 |
| --- | --- |
| GUID | `loop-process-tool` |
| 输入 | `WhileCondition`（SingleInt，optional）：已绑定时每轮读取，0 退出；未绑定则按次数循环 |
| 输出 | `IterationIndex`（SingleInt）：实际执行的轮数 |
| 属性 | `MaxIterations`（SingleInt，默认 100）：同时防止死循环 |
| 构造 | `WhileCondition`（可选输入）、`IterationIndex`（输出）、`MaxIterations`、`ProcessIID`（子过程 iid，指向所在 Process 的子图） |
| 功能 | 每轮为子过程创建独立的 `ExecutionScope`（继承引擎/取消令牌/截止时间，换新的 `LoopControl`），执行后检查 break |

### ConditionProcessTool（`condition_process_tool.h/.cpp`）

按条件选择子过程。

| 项 | 内容 |
| --- | --- |
| GUID | `condition-process-tool` |
| 输入 | `Condition`（SingleInt，必选）：非 0 走 Then，0 走 Else |
| 子过程 | 第 1 个为 Then，第 2 个为 Else；Else 缺省时条件为假直接跳过（不算失败） |
| 构造 | `Condition`（输入）、`ThenProcessIID` / `ElseProcessIID`（子过程 iid，指向所在 Process 的子图） |
| 功能 | 选中的子过程以同一个 `ExecutionScope` 同步执行，因此循环体内的 Break 仍然有效 |

## 占位类（未实现）

以下文件仅含 MIT 许可证头，无类定义，属“已规划、未实现”：

| 文件 | 按命名的预期职责 |
| --- | --- |
| `async_process.h/.cpp` | `AsyncProcess` 异步过程工具 |
| `sync_procedure_tool.h/.cpp` | `SyncProcedureTool` 同步流程工具 |

## 与 core 的关系

已实现的工具类继承 `agv::core::Tool`，必须实现两个纯虚函数：

- `getClsGuid()` — 返回类 GUID，供 `ToolFactory` 按 clsid 创建。
- `requestOutputData(agv::core::ExecutionScope& scope)` — 实现算法，经 Pin 读写数据；`scope` 提供引擎与取消状态。

基类提供的关键接口：`declareSinkPins/declareSourcePins`（构造期一次性声明，之后封闭）、`declareProperty`、`propertyInt/Float/String/Strings`、`setPropertyInt/...`、`checkPinDataCompatible`、`getSinkPin/getSourcePin`。工具类依赖 core 的 `DataSpec/DataBuffer/SinkPin/SourcePin/ToolProperty/Process/Engine` 与 basic 的 `AGV_LOG_*` 日志。

## 扩展示例

新增一个标准工具的步骤见 [扩展指南](../05-development/extension-guide.md)；`StringProcessTool` 是“属性配置 + 子过程调度”的参考范例，`WaitProcessTool` 是“异步工作等待”的参考范例。
