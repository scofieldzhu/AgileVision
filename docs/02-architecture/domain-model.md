# 领域模型

## 3.1 模型总览

框架的核心领域概念自上而下为：**方案（Solution）→ 流程（Procedure）→ 过程（Process）→ 工具（Tool）→ 引脚（Pin）**。其中 Process 与 Tool 通过 ProcessManager 形成可递归的树结构，Tool 之间通过 Pin 形成数据流图。

| 概念 | 类名 | 命名空间 | 语义 |
| --- | --- | --- | --- |
| 方案 | `Solution` | `agv::core` | 顶层容器与运行入口，持有一个 Engine 与多个 Procedure |
| 流程 | `Procedure` | `agv::core` | 一个可执行流程单元，持有一个根 Process |
| 过程 | `Process` | `agv::core` | 基本执行单元，持有多个 Tool，可嵌套子 Process |
| 工具 | `Tool` | `agv::core` | 抽象算法工具，由插件 DLL 实现，持有 Pin 字典与子过程管理器 |
| 引脚 | `SinkPin` / `SourcePin`（互不继承） | `agv::core` | 工具的数据输入/输出端口，公共描述由 `PinDesc` 组合持有 |
| 属性 | `ToolProperty` / `PropertyDesc` | `agv::core` | 工具自身的可持久化配置值，不属于引脚、不参与数据流连接 |
| 数据规格 | `DataSpec` | `agv::core` | 描述 Pin 的主类型、子类型、数组形态 |
| 数据缓冲 | `DataBuffer` | `agv::core` | 按 DataSpec 存储实际数据，Pin 间共享的数据载体 |
| 引擎 | `Engine` | `agv::core` | 基于线程池的同步/异步调度器 |
| 子过程容器 | `ProcessManager` | `agv::core` | Tool 持有的子 Process 列表，实现树形嵌套 |
| 连接描述 | `SourceRef` / `ToolLinkage` | `agv::core` | 输入引脚对上游输出引脚的单向引用（含元素下标）与高层三元组 |
| 依赖图 | `RelationshipNetwork` | `agv::core` | 基于有向图的工具依赖关系，支持环检测 |
| 执行作用域 | `ExecutionScope` | `agv::core` | 一次执行的引擎、工作号、取消令牌、截止时间与循环控制；显式传参，不落盘 |
| 全局变量 | `GlobalVariable` | `agv::core` | 基于 `std::any` 的类型安全全局变量容器 |
| 持久化 | `TopologyCodec` | `agv::core` | 拓扑帧编解码器：写结构 + 元数据 + 属性值，引脚数据不参与 |

## 3.2 所有权与组合关系

```
Solution  ──unique_ptr──> Engine
         └──vector<unique_ptr>──> Procedure*
                                   └──shared_ptr──> Process(root)
                                                      ├──vector<shared_ptr>──> Tool*
                                                      │                         ├──map<PinKey, shared_ptr>──> SinkPin*
                                                      │                         ├──map<PinKey, shared_ptr>──> SourcePin*
                                                      │                         └──map<PinKey, unique_ptr>──> ToolProperty*
                                                      │                         └──unique_ptr──> ProcessManager
                                                      │                                            └──vector<shared_ptr>──> Process*（递归）
                                                      └──ProcessManager*（非拥有，指回父管理器）
```

关键所有权约定：

- `Solution` 独占 `Engine` 与所有 `Procedure`（`unique_ptr`），禁止拷贝。
- `Procedure` 以 `shared_ptr` 持有根 `Process`，根的 `iid` 与 Procedure 相同。
- `Process` 以 `shared_ptr` 持有 `Tool` 列表；`Tool` 以 `shared_ptr` 持有各 Pin 与懒创建的 `ProcessManager`。
- `ProcessManager` 的 `owner_` 与 `Process` 的 `manager_`、Tool 的 `joined_process_` 均为**非拥有反向指针**。

## 3.3 Solution（方案）

定义于 `core/solution.h/.cpp`。

| 项 | 内容 |
| --- | --- |
| 关键成员 | `unique_ptr<Engine> engine_`、`map<string, WkId> work_ids_`、`vector<ProcedureUPtr> procedure_list_` |
| 构造 | `explicit Solution(size_t max_run_thread_number)`，构造时创建 Engine 并设定线程池大小 |
| 流程管理 | `createProcedure(iid)`（重复 iid 返回 `nullptr` 并告警）、`findProcedure`、`removeProcedure`、`removeAll`、`numberOfProcedures` |
| 执行 | `run(bool async_run)`：对每个 `activeRun()` 的 Procedure 调用 `run(*engine_, async_run)`，记录返回的工作号 |
| 持久化 | `serializeToBytes()` / `loadBytes()`，用 `VecProxy<Procedure*, true>` 引用流程列表 |

## 3.4 Procedure（流程）

定义于 `core/procedure.h/.cpp`。

| 项 | 内容 |
| --- | --- |
| 关键成员 | `shared_ptr<Process> root_`、`string iid_`、`String alias_`、`bool active_run_ = true` |
| 根过程 | 构造时创建，iid 与 Procedure 相同；`mutableRoot()` / `root()` |
| 执行 | `WkId run(Engine&, bool async_run)`：异步模式 `engine.commit(root_, finish_cb)` 并返回 work_id；同步模式 `engine.syncRunProcess(root_)` 返回 `kNullId` |
| 持久化 | `serializeToBytes/loadBytes`：组合 iid、alias 与 root 的字节流 |

## 3.5 Process（过程）

定义于 `core/process.h/.cpp`。

| 项 | 内容 |
| --- | --- |
| 关键成员 | `vector<ToolSPtr> tools_`、`string iid_`、`String alias_`、`atomic<WkId> last_work_id_`、`Timestamp timestamp_`、`bool interrupt_`、`mutex run_mutex_`、`ProcessManager* manager_` |
| 工具管理 | `appendTool` / `insertTool` / `removeTool` / `findTool` / `existsTool`；增删时同步 Tool 的 `joined_process_` |
| 执行 | `run()`（无参）自建本地 scope 后走 `run(scope)`；后者在 `run_mutex_` 内编译执行计划、按稳定拓扑序调用 `Tool::run(scope)`，失败不短路；每轮检查 `interrupt_` 与 scope 取消状态 |
| 层级寻址 | `findChildProcess`（递归）、`getRootProcess` 沿 `manager_->owner()->joinedProcess()` 回溯根 |
| 持久化 | 组合 iid、alias 与各 Tool 字节流 |

## 3.6 Tool（工具）

定义于 `core/tool.h/.cpp`，抽象基类。

| 项 | 内容 |
| --- | --- |
| 内建引脚 | 构造时自动添加 `SingleInt()` 的 SourcePin，键为 `Tool::kStatusPinKey = "Status"`；取值 0=成功、1=Pin 兼容检查失败、2=作用域已取消/超时被跳过、3=`requestOutputData` 失败 |
| 纯虚接口 | `getClsGuid()`（类 GUID）、`requestOutputData(ExecutionScope&)`（派生类实现算法并产出数据） |
| 布局封闭 | 端口在构造期声明，`sealPinLayout()` 后不可增删；拓扑帧只能校验/更新已声明端口的元数据，出现未声明端口即拒绝加载 |
| 虚函数 | `serializeToBytes/loadBytes`、`clone()`（基类默认返回 `nullptr`） |
| 公共接口 | `run()`、`connect(sink_key, SourceRef)`、`getSourcePin/getSinkPin`、`propertyInt/Float/String/Strings`、`setPropertyInt/...`、`propertyMetadata()`、`setName/name/iid`、`joinedProcess` |
| 保护接口 | `declareSinkPins/declareSourcePins`（构造期一次性声明）、`declareProperty`、`autoCreateProcesManager`、`checkPinDataCompatible`；`addSinkPin/addSourcePin` 仅作为声明实现 |
| 关键成员 | `string iid_`、`String name_`、`SinkPinDict sink_pins_`、`SourcePinDict source_pins_`、`PropertyDict properties_`、`unique_ptr<ProcessManager> child_process_manager_`、`ProcessPtr joined_process_` |

`run(scope)` 流程：作用域已取消/超时（置 2 并跳过）→ Status=0 → `checkPinDataCompatible()`（失败置 1）→ `requestOutputData(scope)`（失败置 3）→ 返回成功。

## 3.7 Pin 体系

| 类型 | 关键成员 | 角色 |
| --- | --- | --- |
| `PinDesc`（值对象） | `DataSpec spec`、`String alias`、`bool deprecated`、`Tool* owner` | 两个引脚类**组合**持有的公共描述；无虚函数、无继承 |
| `SinkPin` | `bool optional_`、`SourceRef source_ref_`、`DataBuffer fallback_`（可选） | 数据输入：引用上游 SourcePin；可选携带 fallback 默认值，未绑定时经 `dataBuffer()` 读取 |
| `SourcePin` | `DataBuffer data_buffer_`、`vector<SinkPin*> sinks_` | 数据输出：数据的实际存储点，并登记下游输入引脚 |

两个引脚类**互不继承**，接口按各自语义定义：只有 SinkPin 有 `bind/unbind` 与可选 fallback（`setDefaultValue/hasFallback/dataBuffer`），只有 SourcePin 有 `attach/detach/sinks`。二者通过组合共享 `PinDesc`（规格/别名/弃用/owner）。`Tool` 用两张类型化字典（`map<PinKey, shared_ptr<T>>`）分别持有，查找是一次 `map::find`，不需要类型判定，也不需要 `dynamic_cast`。方向由 `PinDirection{kIn, kOut}` 表达；帧内的记录类型与方向解耦（0/1 是方向，2 只用于读取 v1 旧属性记录），不再是类型体系的一环。

### 3.7.1 属性（Property）

属性是**工具自己的配置**，不是引脚：没有 `PinDesc`、不进引脚表、不能连数据流。子类在构造时声明，框架负责持久化与反射：

- 声明：`declareProperty(key, DataSpec, alias)` 或带默认值的重载（`int/float/String`，仅支持定长标量）—— 仅子类可调用，重复 key 返回 false；默认值随描述保存，可由 `resetProperty(key)` 恢复。
- 读写：`propertyInt/Float/String(key, idx)` 与 `setPropertyInt/...`；数组型用 `propertyStrings` / `setPropertyStrings`；`propertySize/resizeProperty` 管理长度。
- 校验与联动：`setPropertyValidator` 在写入前裁决（返回 false 则拒绝且原值不变），`setPropertyChangedHandler` 在写入成功后通知——子类据此裁剪取值、失效缓存或触发重算。两者是 `std::function` 而非虚函数：新增虚函数会破坏插件 vtable，扩展点优先走回调。
- 复杂状态：`propertyBytes/setPropertyBytes` 提供 `kBytes` 属性的不透明存取，工具可把自己的结构编码进一个属性，框架只负责持久化与反射，不解释内容。
- 反射：`propertyMetadata()` 返回 `PropertyMetadata`（key/类型/数组长度/别名/默认值文本），与 `pinMetadata()` 分表，供 UI 分别渲染「数据端口」与「参数面板」；默认值文本目前只在 C++ 侧提供（C ABI 尚未扩展该字段）。
- 持久化：工具帧的 `PRPS` 段携带全部属性；v1 旧帧里写在"属性引脚记录"（记录类型 2）中的值在加载时自动迁入属性表。默认值不落盘：它是工具类的声明属性，加载时只恢复当前值。

## 3.8 数据规格与数据缓冲

**DataSpec**（`struct`）：`DataType major_type`（`kUnk/kInt/kFloat/kString/kBytes/kImage`）、`unsigned int subtype`、`unsigned int arry_size`（0 表示动态长度）。静态工厂 `Single* / StaticArray / DynamicArray`；`compatibleWith()` 要求三个字段**完全相等**。

**DataBuffer**：按 DataSpec 存储实际数据。
- `ByteBuffer fundamental_bytes_`：连续存储 `kInt/kFloat/kImage`。
- `MultiByteBuffers bytes_table_`：逐元素存储 `kString/kBytes`。
- 类型化 API：`setIntValue/getIntValue/getIntPointer`、`setFloatValue/...`、`setImageValue/...`、`setStringValue/...`、`setBytesValue/...`、`resize`（仅动态数组）、`erase`、`valueSize`。
- 所有读写先校验类型与索引，失败记 `AGV_LOG_ERROR` 并返回空/`nullopt`。

注意区分：`agv::core::DataType`（Pin 数据主类型）与 `GlobalVariable::DataType`（`DT_BOOLEAN/DT_INT/DT_FLOAT/DT_STRING`）是两个不同枚举。

## 3.9 连接与上下文结构

| 结构 | 内容 |
| --- | --- |
| `SourceRef` | `SourcePin* pin` + `uint32_t data_location`（输出数组元素下标），提供 `operator bool`、`isNull`、`operator==` |
| `ToolLinkage` | 高层连接三元组：`source`、`source_key`、`data_location`、`sink`、`sink_key`；`isValid()` 要求字段齐全 |
| `ExecutionScope` | `Engine* engine`、`WkId root_work_id`、`shared_ptr<AbortToken> abort`、`shared_ptr<LoopControl> loop`、`deadline`；`isCancelled()/isExpired()` |
| `VertexData` / `ArcData` | `RelationshipNetwork` 的有向图顶点/弧数据，弧携带 produce/consume pin key 与 data_location |

## 3.10 工厂与插件生命周期

`ToolFactory`（`core/tool_factory.h/.cpp`）通过 `DynamicLibraryLoader` 加载工具 DLL：

1. `loadToolFile(path)`：`load()` 后解析 `GetToolClsID`、`CreateToolInstance`、`DestroyToolInstance` 三个基础符号；随后做**类布局校验**——`GetToolLayoutVersion` 必须导出且等于 `kToolLayoutVersion`，否则拒绝加载（C++ 布局无法跨版本兼容）。最后做元数据协商：可选 `GetToolABIVersion` 缺失时按 v1 兼容，超出宿主支持范围拒绝；v2 起要求 `GetToolMeta` 并校验 clsid/版本一致性、Pin 与属性数量上限，元数据立即拷贝为值语义结构。
2. `createTool(clsid, iid)`：按 clsid 找到 DllInfo，调用创建函数生成 `Tool*`，用 `shared_ptr<Tool>(instance, destroy_func)` 包装——**将 DLL 的销毁函数作为删除器**，保证跨模块正确释放。
3. `getToolMeta(clsid, out)`：查询优先级为显式注册（`registerMetadata`）> DLL v2 元数据 > 创建临时实例反射（`Tool::pinMetadata()`）；`getAllToolMetas()` 按 clsid 去重枚举，供 UI 自动生成配置界面。
4. `unloadAll()`（析构时自动调用）：卸载所有 DLL 并清空字典。

## 3.11 持久化的边界

持久化集中由 `TopologyCodec` 完成（见 [序列化体系](serialization.md)），覆盖 `Solution → Procedure → Process → Tool` 的结构、引脚元数据（spec/alias/deprecated/optional）、连接表（consume key → source iid + produce key + data_location）与属性值。**引脚数据（SourcePin 的 DataBuffer）不落盘**——它是管道运行时的瞬时值；工具帧尾部另有可选子过程段，递归嵌入 `Process` 帧，任意层级的 `Tool → ProcessManager → Process` 树均可往返，深度上限 16 层、节点上限 256。`ExecutionScope` 与 `GlobalVariable` 不参与方案持久化。
