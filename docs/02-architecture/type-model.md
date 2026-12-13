# 类型模型图（Mermaid）

> 依据提交 `87aaef1` 的源码绘制，描述 `agv::core` 的领域对象、执行与持久化类型及其关系。
> Mermaid 在 GitHub / VS Code（Mermaid 预览插件）/ JetBrains 插件中可直接渲染（`classDiagram` 的 `namespace` 需要 Mermaid ≥ 9.1）。
> 已导出渲染图（SVG/PNG，见第 5 节），无需扩展也能查看；重新生成方式同样见第 5.4 节。

图例：`*--` 组合（拥有生命周期）、`o--` 聚合、`-->` 关联（非拥有）、`..>` 依赖、`<|--` 继承。
成员前的 `+` / `#` / `-` 对应 public / protected / private。

## 1. 领域对象

```mermaid
classDiagram
    namespace agv_core {
        class Solution {
            -unique_ptr~Engine~ engine_
            -vector~ProcessUPtr~ process_list_
            +waitAll(timeout) bool
            +cancelAll(wait_infinite) void
            +createProcess(iid) Process*
            +findProcess(iid) ConstProcessPtr
            +numberOfProcesses() size_t
            +run(options) void
            +stop() void
            +isRunning() bool
        }
        class RunMode {
            <<enumeration>>
            kSingle
            kLoop
        }
        class RunOptions {
            +RunMode mode
            +uint max_cycles
            +milliseconds interval
            +bool stop_on_failure
        }
        class Process {
            -ProcessList child_processes_
            -Process* parent_process_
            -string iid_
            -String alias_
            -ToolList tools_
            +appendTool(t) void
            +appendChild(p) void
            +removeChild(iid) void
            +findChild(iid, recursive) ConstProcessPtr
            +getRoot() ConstProcessPtr
            +ensureExecutionPlan() bool
            -execute(scope, mode) bool
        }
        class ProcessRunMode {
            <<enumeration>>
            kTopological
            kConfiguredOrder
            kParallelLayers
        }
        class Tool {
            <<abstract>>
            #SinkPinDict sink_pins_
            #SourcePinDict source_pins_
            #PropertyDict properties_
            -Process* host_process_
            -bool layout_sealed_
            +hostProcess() Process*
            +connect(sink_key, source) bool
            +getSinkPin(key) ConstSinkPinPtr
            +getSourcePin(key) ConstSourcePinPtr
            +collectLinks() ToolLinkageList
            +run(scope) bool
            +sealPinLayout() void
            +getClsGuid() string
            +iid() string
            +name() String
            #requestOutputData(scope) bool
        }
        class SinkPin {
            -PinDesc desc_
            -bool optional_
            -bool has_fallback_
            -SourcePin* source_
            -PinKey source_key_
            -DataBuffer fallback_
            +bind(source, source_key) void
            +unbind() void
            +source() SourcePin*
            +sourceKey() PinKey
            +dataBuffer() DataBuffer
        }
        class SourcePin {
            -PinDesc desc_
            -DataBuffer data_buffer_
            -vector~SinkPin~ sinks_
            +attach(sink) void
            +detach(sink) void
            +detachAll() void
            +dataBuffer() DataBuffer
        }
        class PinDesc {
            +DataSpec spec
            +String alias
            +bool deprecated
            +Tool* owner
        }
        class ToolProperty {
            -PropertyDesc desc_
            -DataBuffer data_buffer_
        }
        class PropertyDesc {
            +DataSpec spec
            +String alias
            +PropertyValue default_value
        }
        class PropertyValue {
            +DataType type
            +int int_value
            +float float_value
            +String string_value
            +ByteBuffer bytes_value
        }
        class ToolLinkage {
            +ConstToolPtr source
            +PinKey source_key
            +ConstToolPtr sink
            +PinKey sink_key
        }
        class PinDecl {
            +PinKey key
            +DataSpec spec
            +String alias
            +bool optional
            +bool deprecated
            +PropertyValue default_value
        }
        class PinBinding {
            +string sink_key
            +string source_iid
            +string source_key
        }
        class DataSpec {
            +DataType major_type
            +uint subtype
            +uint arry_size
            +compatibleWith(ds) bool
        }
        class DataType {
            <<enumeration>>
            kInt
            kFloat
            kString
            kBytes
            kImage
            kBool
        }
        class DataBuffer {
            -DataSpec ds_
            -ByteBuffer fundamental_bytes_
            -atomic~uint64~ version_
            +getIntValue(idx) optional~int~
            +setIntValue(v, idx) void
            +snapshot() DataBufferSnapshot
        }
        class GlobalVariable {
            -DataType data_type_
            -any value_
        }
    }
    namespace agv_toolbox {
        class LoopProcessTool
        class ConditionProcessTool
        class BranchProcessTool
        class AsyncProcessTool
        class StringProcessTool
        class WaitProcessTool
        class BreakTool
    }
    namespace agv_sample {
        class ConstantIntTool
    }

    Solution ..> RunOptions : run(options)
    RunOptions "1" --> "1" RunMode
    Solution "1" *-- "0..*" Process : 拥有（根过程）
    Process "1" *-- "0..*" Tool : tools_
    Process "1" o-- "0..*" Process : child_processes_
    Process "0..1" --> "1" Process : parent_process_
    Tool "1" *-- "0..*" SinkPin : sink_pins_
    Tool "1" *-- "0..*" SourcePin : source_pins_
    Tool "1" *-- "0..*" ToolProperty : properties_
    Tool "0..1" --> "1" Process : host_process_
    SinkPin "0..*" --> "0..1" SourcePin : source_
    SourcePin "0..*" --> "0..*" SinkPin : sinks_
    SinkPin "1" *-- "1" PinDesc
    SourcePin "1" *-- "1" PinDesc
    ToolProperty "1" *-- "1" PropertyDesc
    ToolProperty "1" *-- "1" DataBuffer
    SinkPin "1" *-- "1" DataBuffer : fallback_
    SourcePin "1" *-- "1" DataBuffer : data_buffer_
    PinDesc "1" --> "1" DataSpec
    PropertyDesc "1" --> "1" DataSpec
    PropertyDesc "1" --> "1" PropertyValue
    DataBuffer "1" --> "1" DataSpec
    DataSpec "1" --> "1" DataType
    PropertyValue "1" --> "1" DataType
    Tool ..> PinDecl : declareSinkPins / declareSourcePins
    Tool ..> ToolLinkage : collectLinks
    Tool ..> PinBinding : serialize
    Tool <|-- LoopProcessTool
    Tool <|-- ConditionProcessTool
    Tool <|-- StringProcessTool
    Tool <|-- WaitProcessTool
    Tool <|-- BranchProcessTool
    Tool <|-- AsyncProcessTool
    Tool <|-- BreakTool
    Tool <|-- ConstantIntTool
```

要点：

- `Process` 与 `Tool` 是**组合**：工具由 `Process` 独占负责，随过程销毁（`tools_`，Process 是唯一长期持有者）。
- `Process` 与子过程是**聚合**：`child_processes_` 是共享引用（`shared_ptr`），子过程可被多处按 iid 引用、可独立于引用存在；`parent_process_` 回指父过程（非拥有）。
- `SinkPin` 用 `SourcePin*` + `PinKey` 引用上游（非拥有）；`SourcePin::sinks_` 是反向索引（非拥有），二者由 `SinkPin::bind/unbind` 成对维护。
- 引脚与属性的值都存放在 `DataBuffer`，但**只有属性值参与持久化**；引脚数据是运行期瞬时值。
- `Tool::host_process_` 是工具到所属 Process 的非拥有反向指针，控制流工具据此按 iid 解析所在进程的子图。

## 2. 执行与持久化

```mermaid
classDiagram
    namespace agv_core {
        %% 以下四个类型在「领域对象」图中展开，这里只作为引用目标
        class Solution {
            <<domain object>>
        }
        class Process {
            <<domain object>>
        }
        class Tool {
            <<domain object>>
        }
        class ToolLinkage {
            <<domain object>>
        }
        class Engine {
            -WorkTableType running_work_table_
            -ResultTableType completed_results_
            -IdSeed~WkId~ work_id_seed_
            -ThreadPool thread_pool_
            +commit(p, cb, parent, mode) WkId
            +cancel(w, wait_infinite) void
            +wait(w, timeout) WaitResult
            +runBatch(tasks) bool
            +getResult(w, out) bool
        }
        class Work {
            <<struct>>
            +Process* process
            +ExecutionScope scope
            +promise~WorkResult~ prm
            +future~WorkResult~ fut
        }
        class WorkResult {
            +WkId work_id
            +bool success
            +bool cancelled
            +string error
            +milliseconds elapsed
        }
        class ExecutionScope {
            +Engine* engine
            +WkId root_work_id
            +shared_ptr~AbortToken~ abort
            +shared_ptr~LoopControl~ loop
            +bool has_deadline
            +time_point deadline
        }
        class AbortToken {
            -atomic_bool cancelled_
            -shared_ptr~AbortToken~ parent_
            +cancel() void
            +cancelled() bool
        }
        class LoopControl {
            -atomic_bool break_
            +requestBreak() void
            +breakRequested() bool
        }
        class ProcessRunner {
            +runChildInline(child, scope)$ bool
            +runAsync(child, scope)$ WkId
            +wait(child, scope, timeout)$ WaitResult
            +findChild(host, iid)$ Process*
        }
        class ToolFactory {
            -CreatorFunc creator
            -DllInfo dlls_
            +createTool(clsid, iid) ToolUPtr
            +loadToolFile(path) bool
            +registerCreator(clsid, fn) bool
            +getToolLayoutVersion(clsid) int
        }
        class TopologyCodec {
            +Write(solution)$ ByteBuffer
            +Read(buffer, size, solution, factory)$ size_t
        }
        class RelationshipNetwork {
            +buildFrom(root, recursive) void
            +checkCycle() bool
            +topologicalLevels(levels) bool
            +makeRelationship(linkage) void
        }
    }
    Solution "1" *-- "1" Engine : engine_
    Engine "1" *-- "0..*" Work : running_work_table_
    Work *-- "1" ExecutionScope
    Work ..> WorkResult : 完成后写入
    ExecutionScope --> "1" AbortToken : abort
    ExecutionScope --> "0..1" LoopControl : loop
    ProcessRunner ..> Engine : commit / wait
    Engine ..> Process : 运行
    Process "1" ..> RelationshipNetwork : 派生依赖与分层
    RelationshipNetwork ..> ToolLinkage : 弧数据
    ToolFactory ..> Tool : 创建
    TopologyCodec ..> Solution : 编码 / 解码
    TopologyCodec ..> Tool : 重建
```

要点：

- `Work` 是 `Engine` 的私有嵌套结构，图中单独列出只为展示字段；`ExecutionScope` 以**值**成员放在 `Work` 内。
- `ExecutionScope` 由 `Engine::commit` 创建，沿 `Process::execute(scope, mode)` → `Tool::run(scope)` → `requestOutputData(scope)` 显式下传，不依赖 thread-local。
- 控制流工具需要跑完子过程再继续时用 `ProcessRunner::runChildInline`（当前线程内联执行、复用父 scope）；异步执行用 `commit(child, cb, &scope)` 继承父令牌与截止时间。
- 持久化统一走 `TopologyCodec`，领域对象的 `serializeToBytes/loadBytes` 只是兼容门面。

## 3. 关系语义速查

| 边 | 含义 | 代码位置 |
| --- | --- | --- |
| `Solution *-- Process` | 方案拥有根过程（`unique_ptr`），根过程即流程 | `solution.h` |
| `Solution ..> RunOptions` | 运行模式参数（单次/循环、轮次、间隔） | `solution.h` |
| `Process *-- Tool` | 过程拥有工具（`unique_ptr` + `ToolDeleter`） | `process.h` |
| `Process o-- Process` | 过程聚合子过程（共享引用，方案 B） | `process.h` |
| `Process --> Process` | 子过程回指父过程（非拥有） | `parent_process_` |
| `Tool *-- SinkPin/SourcePin` | 工具拥有引脚 | `tool.h` |
| `SinkPin --> SourcePin` | 下游引脚引用上游（非拥有） | `SinkPin::source_` |
| `SourcePin --> SinkPin` | 上游维护的反向索引（非拥有） | `SourcePin::sinks_` |
| `Tool --> Process` | 工具回指所属过程（非拥有） | `Tool::host_process_` |
| 继承：各 `*Tool` → `Tool` | 标准工具与示例插件继承 `Tool` | `agv_toolbox/tools/*/logic/`、`sample_tool/` |

## 4. 版本与 ABI

| 常量 | 当前值 | 含义 |
| --- | --- | --- |
| `kToolLayoutVersion` | 6 | 插件编译期 Tool/SinkPin/SourcePin/ToolProperty 类布局版本，精确匹配才能加载 |
| `kTopologyVersion` | 6 | 拓扑帧版本（子过程段已在进程帧；v6 去掉 active_iid），读取端接受 1–6 |
| `kToolAbiCurrent` | 4（`kToolAbiV4`） | 插件元数据格式版本（`ToolMetaC`/`PropertyMetaC` 布局） |

## 5. 渲染产物

> 由 `@mermaid-js/mermaid-cli` + 本机 Chrome 导出（`htmlLabels: false`，纯 `<text>` SVG，不含 `foreignObject`），
> 与源码一起提交；Markdown 预览即使不支持 Mermaid，也能直接看到图。

### 5.1 领域对象

![类型模型：领域对象](images/type-model-domain.svg)

### 5.2 执行与持久化

![类型模型：执行与持久化](images/type-model-execution.svg)

### 5.3 位图版本（适合贴文档 / PPT）

| 图 | 文件 | 尺寸 |
| --- | --- | --- |
| 领域对象 | [type-model-domain.png](images/type-model-domain.png) | 1568×3750 |
| 执行与持久化 | [type-model-execution.png](images/type-model-execution.png) | 1568×3032 |

### 5.4 重新生成

```powershell
# 一次性准备（跳过 Chromium 下载，复用本机 Chrome）
npm i @mermaid-js/mermaid-cli
# 把本文档里的两个 mermaid 块分别存为 01-domain.mmd / 02-execution.mmd，然后：
mmdc -i 01-domain.mmd -o type-model-domain.svg -p puppeteer.json -c mermaid-config.json -b transparent
mmdc -i 01-domain.mmd -o type-model-domain.png -p puppeteer.json -c mermaid-config.json -b white -s 2
mmdc -i 02-execution.mmd -o type-model-execution.svg -p puppeteer.json -c mermaid-config.json -b transparent
mmdc -i 02-execution.mmd -o type-model-execution.png -p puppeteer.json -c mermaid-config.json -b white -s 2
```

其中 `puppeteer.json` 的 `executablePath` 指向本机 Chrome（或 Edge），`mermaid-config.json` 设置 `htmlLabels: false` 与中文字体，确保 SVG 脱离浏览器也能正确显示文字。

## 6. 备注

- 本图只覆盖 `agv::core` 与工具子类；`agv` 根的 `String` / `ByteBuffer` / `ImageData` / `ThreadPool` / `IdSeed` 等基础类型未展开。
- 若需要更紧凑的布局或 C++ 头文件直出，可改用 PlantUML（`@startuml` + `!include` 手动映射）；当前 Mermaid 版本已能覆盖全部关系。
