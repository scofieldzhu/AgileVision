# 领域模型

## 3.1 模型总览

框架的核心领域概念自上而下为：**工程（根 Process）→ 过程（Process）→ 工具（Tool）→ 引脚（Pin）**。工程本身就是一棵根 Process 树，根节点的子过程即流程/画布；Process 通过其子 Process 列表形成可递归的树结构（子图由 Process 聚合引用、工具按 iid 引用），Tool 之间通过 Pin 形成数据流图。Engine 不再属于任何容器，由使用方独立持有。

| 概念 | 类名 | 命名空间 | 语义 |
| --- | --- | --- | --- |
| 工程 | `Process`（根） | `agv::core` | 一棵根 Process 树；子过程即流程/画布，序列化即整棵树 |
| 调度器 | `Engine` | `agv::core` | 独立实例（非容器成员），提供 commit/startLoop/wait/cancel |
| 过程 | `Process` | `agv::core` | 基本执行单元，持有多个 Tool，可嵌套子 Process |
| 工具 | `Tool` | `agv::core` | 抽象算法工具，由插件 DLL 实现，持有 Pin 字典与属性表 |
| 引脚 | `SinkPin` / `SourcePin`（互不继承） | `agv::core` | 工具的数据输入/输出端口，各自直接持有 `spec/alias` 字段，SourcePin 另有 owner 回指 |
| 属性 | `ToolProperty` / `PropertyDesc` | `agv::core` | 工具自身的可持久化配置值，不属于引脚、不参与数据流连接 |
| 数据规格 | `DataSpec` | `agv::core` | 描述 Pin 的主类型、子类型、数组形态 |
| 数据缓冲 | `DataBuffer` | `agv::core` | 按 DataSpec 存储实际数据，Pin 间共享的数据载体 |
| 引擎 | `Engine` | `agv::core` | 基于线程池的同步/异步调度器 |
| 子图 | `Process`（`children_`） | `agv::core` | Process 聚合引用的子 Process 列表（`shared_ptr` 持有，严格单父树），工具按 iid 引用，实现树形嵌套 |
| 连接描述 | `ToolLinkage` | `agv::core` | 高层连接三元组：source → sink + 各自 pin key |
| 执行作用域 | `ExecutionScope` | `agv::core` | 一次执行的引擎、工作号、取消令牌、截止时间与循环控制；显式传参，不落盘 |
| 全局变量 | `GlobalVariable` | `agv::core` | 基于 `std::any` 的类型安全全局变量容器 |
| 持久化 | `TopologyCodec` | `agv::core` | 拓扑帧编解码器：写结构 + 元数据 + 属性值，引脚数据不参与 |

## 3.2 所有权与组合关系

```
Engine（独立实例）
Process(root)  ──vector<unique_ptr>──> Tool*（组合：随过程销毁）
                                    │                         ├──map<PinKey, shared_ptr>──> SinkPin*
                                    │                         ├──map<PinKey, shared_ptr>──> SourcePin*
                                    │                         └──map<PinKey, unique_ptr>──> ToolProperty*
                                    ├──vector<shared_ptr>──> Process*（聚合：共享持有、严格单父，递归）
                                    └──Process*（非拥有，指回父 Process）
```

关键所有权约定：

- 工程由使用方持有一个根 `Process`（独占）；子过程为 `shared_ptr` 聚合引用，根 `Process` 的 `iid` 即工程 iid。`Engine` 独立于领域对象，由使用方按需创建。
- `Process` 与 `Tool` 是组合：工具由 `Process` 独占负责、随过程销毁（`tools_` 为 `unique_ptr`）。
- `Process` 与子 `Process` 是聚合：`children_` 以 `shared_ptr` 持有子过程（延长生命周期），但**树是严格的**——每个子过程只能有一个父过程，`appendChild` 拒绝自引用/祖先环/已有父过程的子过程；`removeChild`/`clearChildren` 拒绝移除执行中的子过程。`parent_` 回指父过程（非拥有）。树结构操作由进程树级递归锁串行化。`Tool` 以 `shared_ptr` 持有各 Pin，不再持有子图容器。
- `Process` 的 `parent_` 与 Tool 的 `host_process_` 均为**非拥有反向指针**（前者指父 Process，后者指所属 Process）。

## 3.3 工程 = 根 Process 树

原 `Solution` 容器已删除。一个工程就是一棵根 `Process` 树：

- 流程/画布 = 根节点的子过程（`appendChild` / `child()` / `sizeOfChildren()`）；
- 保存/打开 = `Process::serializeToBytes()` / `loadBytes(..., ToolFactory*)`，编码整棵树；
- 执行 = 独立 `Engine` 的 `commit`（单次）或 `startLoop`（循环），不再有容器级 `run()`；
- 工程元数据（名称/版本/客户信息）由上层（Studio 的 `SchemeMeta` JSON 段）自行保存，core 不感知。

## 3.4 流程（已并入根 Process）

原 `Procedure` 层已删除：流程的 `iid`/`alias` 与执行均由 `Process` 承担（见 3.3）。产品尚未发布，旧方案文件（含已删除的 Solution 帧）不再提供兼容读取。

## 3.5 Process（过程）

定义于 `core/process.h/.cpp`。

| 项 | 内容 |
| --- | --- |
| 关键成员 | `vector<ToolUPtr> tools_`、`string iid_`、`String alias_`、`atomic<WkId> last_work_id_`、`atomic<Engine*> active_engine_/last_engine_`、`Timestamp timestamp_`、`mutex run_mutex_`、`mutex structure_mutex_`、`atomic<int> active_runs_`、`ProcessList children_`（`vector<shared_ptr<Process>>`）、`Process* parent_` |
| 工具管理 | `appendTool` / `insertTool` / `removeTool` / `findTool` / `existsTool`；增删时同步 Tool 的 `host_process_`，成功返回 true；同一 Process 内工具 iid 必须唯一，`appendTool`/`insertTool` 拒绝重复 iid |
| 结构编辑安全 | 工具/子过程增删、`clearChildren`、`loadBytes` 在 `structure_mutex_` 内串行；执行期间（`active_runs_ > 0`）一律拒绝并返回 false；`Tool::connect` 同样拒绝；`serializeToBytes` 持结构锁做快照 |
| 树约束 | 严格单父树：`appendChild` 拒绝自引用/祖先环/已有父过程，并拒绝合并后出现重复过程 iid（子树内部及与现有树均须唯一）；`appendChild`/`removeChild`/`clearChildren` 拒绝执行中或含执行中后代的子树；`children_`/`parent_` 与整树序列化/重载由树级递归锁 `treeMutex()` 保护 |
| 引擎归属 | 同一过程同一时刻只能由一个 Engine 执行：`active_engine_` 记录当前执行引擎，跨引擎并发时 `commit` 返回 `kNullId`、执行入口兜底拒绝；`lastWorkId` 按引擎区分 |
| 执行 | 无公共执行入口；私有 `execute(scope, mode)` 由 `Engine` 工作线程调用，在 `run_mutex_` 内编译执行计划、按 `ProcessRunMode` 调用 `Tool::run(scope)`，失败不短路；每轮检查 scope 的取消/超时状态 |
| 层级寻址 | `findChild`（递归，沿 `children_` 下钻）、`getRoot` 沿 `parent_` 回溯根 |
| 持久化 | 组合 iid、alias 与各 Tool 字节流 |

## 3.6 Tool（工具）

定义于 `core/tool.h/.cpp`，抽象基类。

| 项 | 内容 |
| --- | --- |
| 内建引脚 | 构造时自动添加 `SingleInt()` 的 SourcePin，键为 `Tool::kStatusPinKey = "Status"`；取值见 `ToolStatus`（`kOk=0`、`kPinCheckFailed=1`、`kScopeCancelledOrExpired=2`、`kRequestOutputDataFailed=3`） |
| 纯虚接口 | `getClsGuid()`（类 GUID）、`requestOutputData(ExecutionScope&)`（派生类实现算法并产出数据） |
| 布局封闭 | 端口在构造期声明，`sealPinLayout()` 后不可增删；拓扑帧只能校验/更新已声明端口的元数据，出现未声明端口即拒绝加载 |
| 虚函数 | `serializeToBytes/loadBytes`（`clone()` 已移除；需要克隆语义的派生类自行定义非虚方法） |
| 公共接口 | `run()`、`connect(sink_key, SourcePin*)`、`getSourcePin/getSinkPin`、`propertyInt/Float/String/Strings`、`setPropertyInt/...`、`propertyMetadata()`、`setName/name/iid`、`hostProcess`（所属 Process） |
| 配置写入门禁 | 宿主过程执行期间拒绝 `connect`、`setProperty*`/`resizeProperty`/`resetProperty`、`setName` 与属性校验/变更回调；执行结束后恢复（属性值本身由 DataBuffer 内锁保护，但运行期不允许语义变更） |
| 保护接口 | `declareSinkPins/declareSourcePins`（构造期一次性声明）、`declareProperty`、`checkPinDataCompatible`；`addSinkPin/addSourcePin` 仅作为声明实现 |
| 关键成员 | `string iid_`、`String name_`、`SinkPinDict sink_pins_`、`SourcePinDict source_pins_`、`PropertyDict properties_`、`ProcessPtr host_process_` |

`run(scope)` 流程：作用域已取消/超时（置 `ToolStatus::kScopeCancelledOrExpired` 并跳过）→ `ToolStatus::kOk` → `checkPinDataCompatible()`（失败置 `kPinCheckFailed`）→ `requestOutputData(scope)`（失败置 `kRequestOutputDataFailed`）→ 返回成功。

## 3.7 Pin 体系

| 类型 | 关键成员 | 角色 |
| --- | --- | --- |
| `SinkPin` | `bool optional_`、`SourcePin* source_`、`PinKey source_key_`、`DataBuffer fallback_`（可选） | 数据输入：引用上游 SourcePin；可选携带 fallback 默认值，未绑定时经 `dataBuffer()` 读取 |
| `SourcePin` | `DataBuffer data_buffer_`、`vector<SinkPin*> sinks_` | 数据输出：数据的实际存储点，并登记下游输入引脚 |

两个引脚类**互不继承**，接口按各自语义定义：只有 SinkPin 有 `bind/unbind` 与可选 fallback（`setDefaultValue/hasFallback/dataBuffer`），只有 SourcePin 有 `attach/detach/sinks`。二者各自直接定义 `DataSpec spec_`、`String alias_` 字段及 `spec()/alias()`、`setAlias()` 访问器；仅 SourcePin 另有 `Tool* owner_` 与只读 `owner()`（`setOwner()` 私有且仅 Tool 可设置）。`Tool` 用两张类型化字典（`map<PinKey, shared_ptr<T>>`）分别持有，查找是一次 `map::find`，不需要类型判定，也不需要 `dynamic_cast`。方向由 `PinDirection{kIn, kOut}` 表达；帧内的记录类型与方向解耦（0/1 是方向，2 只用于读取 v1 旧属性记录），不再是类型体系的一环。

### 3.7.1 属性（Property）

属性是**工具自己的配置**，不是引脚：不进引脚表、不能连数据流。子类在构造时声明，框架负责持久化与反射：

- 声明：`declareProperty(key, DataSpec, alias)` 或带默认值的重载（`int/float/String`，仅支持定长标量）—— 仅子类可调用，重复 key 返回 false；默认值随描述保存，可由 `resetProperty(key)` 恢复。
- 读写：`propertyInt/Float/String(key, idx)` 与 `setPropertyInt/...`；数组型用 `propertyStrings` / `setPropertyStrings`；`propertySize/resizeProperty` 管理长度。
- 校验与联动：`setPropertyValidator` 在写入前裁决（返回 false 则拒绝且原值不变），`setPropertyChangedHandler` 在写入成功后通知——子类据此裁剪取值、失效缓存或触发重算。两者是 `std::function` 而非虚函数：新增虚函数会破坏插件 vtable，扩展点优先走回调。
- 复杂状态：`propertyBytes/setPropertyBytes` 提供 `kBytes` 属性的不透明存取，工具可把自己的结构编码进一个属性，框架只负责持久化与反射，不解释内容。
- 反射：`propertyMetadata()` 返回 `PropertyMetadata`（key/类型/数组长度/别名/默认值文本），与 `pinMetadata()` 分表，供 UI 分别渲染「数据端口」与「参数面板」；默认值文本目前只在 C++ 侧提供（C ABI 尚未扩展该字段）。
- 编辑器提示：`PropertyEditorHint`（`kDefault/kFolderPicker/kExtensionMultiSelect`）显式表达属性面板使用的编辑器；`declareProperty` 的可选末尾参数写入 `PropertyDesc::editor_hint` 并反射到 `PropertyMetadata.editor_hint` / `PropertyMetaC.editor_hint`。它属于属性 UI 元数据，不属于 `DataSpec`，也不参与 Pin 类型兼容判定。
- 持久化：工具帧尾部的 `PRPS` 段携带全部属性。默认值不落盘：它是工具类的声明属性，加载时只恢复当前值。

## 3.8 数据规格与数据缓冲

**DataSpec**（`struct`）：`DataType data_type`（`kUnk/kInt/kFloat/kString/kBytes/kImage/kBool`，`kUnk=0` 非法/未赋值）、`unsigned int arry_size`（0 表示动态长度）。静态工厂 `Single* / StaticArray / DynamicArray`；`compatibleWith()` 要求 `data_type` 相等，长度相等或任一方为 `0`（动态数组通配）；任一侧类型非法即判不兼容。

**DataBuffer**：按 DataSpec 存储实际数据。
- `ByteBuffer fundamental_bytes_`：连续存储 `kInt/kFloat/kImage`。
- `MultiByteBuffers bytes_table_`：逐元素存储 `kString/kBytes`。
- 类型化 API：`setIntValue/getIntValue`、`setFloatValue/getFloatValue`、`setImageValue/getImageHandle`、`setStringValue/getStringValueCopy`、`setBytesValue/getBytesValue`、`getAllBytesValuesCopy`、`resize`（仅动态数组）、`erase`、`valueSize`。
- 所有读写先校验类型与索引，失败记 `AGV_LOG_ERROR` 并返回空/`nullopt`。

注意区分：`agv::core::DataType`（Pin 数据主类型）与 `GlobalVariable::DataType`（`DT_BOOLEAN/DT_INT/DT_FLOAT/DT_STRING`）是两个不同枚举。

## 3.9 连接与上下文结构

| 结构 | 内容 |
| --- | --- |
| `ToolLinkage` | 高层连接三元组：`source`、`source_key`、`sink`、`sink_key`；`isValid()` 要求字段齐全 |
| `ExecutionScope` | `Engine* engine`、`WkId root_work_id`、`shared_ptr<AbortToken> abort`、`shared_ptr<LoopControl> loop`、`deadline`；`isCancelled()/isExpired()` |

## 3.10 工厂与插件生命周期

`ToolFactory`（`core/tool_factory.h/.cpp`）通过 `DynamicLibraryLoader` 加载工具 DLL：

1. `loadToolFile(path)`：拒绝与其他插件文件或进程内 `registerCreator` 重复的 clsid；`load()` 后解析 `GetToolClsID`、`CreateToolInstance`、`DestroyToolInstance` 三个基础符号；随后做**类布局校验**——`GetToolLayoutVersion` 必须导出且等于 `kToolLayoutVersion`，否则拒绝加载（C++ 布局无法跨版本兼容）。最后做元数据协商：`GetToolABIVersion` 必须导出且等于当前 `kToolAbiV6`（旧 v1–v5 的元数据布局已不兼容，直接拒绝）；`GetToolMeta` 可选：提供时校验 clsid/版本一致性、Pin 与属性数量上限并立即拷贝为值语义结构，再由探针实例与静态元数据逐项比对，不一致拒绝加载；未提供时构造探针实例并由其构造期声明反射生成并缓存元数据。
2. `createTool(clsid, iid)`：按 clsid 找到 DllInfo，调用创建函数生成 `Tool*`，用 `ToolUPtr(instance, ToolDeleter{destroy, loader})` 包装——**将 DLL 的销毁函数作为删除器**，并持有 loader，保证跨模块正确释放。
3. `getToolMeta(clsid, out)`：查询优先级为显式注册（`registerMetadata`）> DLL 已加载元数据（静态或探针反射）> 创建临时实例反射（`Tool::pinMetadata()`）；`getAllToolMetas()` 按 clsid 去重枚举，供 UI 自动生成配置界面。`ToolFactory` 的公开接口由内部递归锁串行化（`getToolMeta` → `createTool` 可同线程重入），支持多线程创建/查询。
4. `unloadAll()`（析构时自动调用）：卸载所有 DLL 并清空字典。

## 3.12 Document（.agvflow 视觉方案文档）

`core/document.h/.cpp` 的 `Document` 是视觉方案文件（扩展名 `.agvflow`）的领域对象：

- 拥有根 `Process`（`root()` 返回 `Process*`，`takeRoot()/setRoot()` 转移/替换所有权）；
- `std::vector<GlobalVariable> globalVariables()` 与 `addGlobalVariable()` 管理全局变量列表；
- `name()/version()/description()` 保存文档级元数据（`name` 默认 "Untitled"，`version` 默认 "1.0"）；
- `serializeToBytes()/loadBytes(..., ToolFactory*)` 编解码内存中的 `AGVD` 文档帧；
- `saveToFile(path)/loadFromFile(path, ToolFactory*)` 读写 `.agvflow`；
- `loadBytes` 先解析到临时对象，失败不改变现有内容；使用 `factory == nullptr` 时只能复用已存在的同 iid 工具，加载全新根通常应传入 `ToolFactory`；
- 文件格式常量：写入版本 `kDocumentFormatVersion`（当前 1）、可读最小版本 `kDocumentMinReadableVersion`（1）、扩展名 `kDocumentFileExtension`（`.agvflow`）；`Document::version()` 是业务字段，不是格式版本。
- 版本状态：项目尚未发布，当前只有 Document 格式 v1 + 根 Process 拓扑 v9；只接受当前组合，未来版本或旧拓扑版本明确拒绝并保持原内容。后续出现正式发布需求时再增加版本化迁移路径（只读旧、写最新）。
- 旧 Studio `AGVSTUDIO3` .agvflow（JSON + 旧根过程帧）不再兼容，不做自动导入；新 `Document` 只识别 `AGVD` 帧。

## 3.11 持久化的边界

持久化集中由 `TopologyCodec` 完成（见 [序列化体系](serialization.md)），覆盖 `Process → Tool` 的结构、引脚元数据（spec/alias/optional）、连接表（sink key → source iid + source key）与属性值。**引脚数据（SourcePin 的 DataBuffer）不落盘**——它是管道运行时的瞬时值；进程帧尾部另有可选子过程段，递归嵌入 `Process` 帧，任意层级的 `Process → 子 Process` 树均可往返，深度上限 16 层、节点上限 256。`ExecutionScope` 与 `GlobalVariable` 不参与方案持久化。
