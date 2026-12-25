# 数据流与引脚连接

## 5.1 数据规格 DataSpec

定义于 `core/data_spec.h/.cpp`（`struct`）。

| 字段 | 类型 | 含义 |
| --- | --- | --- |
| `data_type` | `DataType` | `kUnk / kInt / kFloat / kString / kBytes / kImage / kBool`（`kUnk=0` 为非法/未赋值哨兵） |
| `arry_size` | `unsigned int` | 元素个数，默认 1；**0 表示动态长度** |

静态工厂：`Single(type)`、`SingleInt/SingleFloat/SingleString/SingleBytes/SingleImage`、`StaticArray(type, fixed_size=1)`、`DynamicArray(type)`；判定 `isStaticArray()` / `isDynamicArray()`。

`compatibleWith(other)` 要求 `data_type` 相等，并且 `arry_size` 相等或任一方为 `0`（动态长度通配）。这是 Pin 连接时的类型校验依据：动态数组可连接任意长度的同类型数组，两个不同长度的定长数组仍然不兼容；动态端实际元素数不足由读取方按 `valueSize`/索引检查。

基础类型判定（DataBuffer 内部实现）：`kInt/kFloat/kImage/kBool` 用连续字节存储（元素大小 4/4/`sizeof(ImageData)`/`sizeof(bool)`）；`kString/kBytes` 走逐元素字节表。`kUnk`（数值 0）是非法/未赋值哨兵：Pin 声明与 `compatibleWith` 均拒绝该类型。

## 5.2 数据缓冲 DataBuffer

定义于 `core/data_buffer.h/.cpp`，是 Pin 间共享的数据载体。

| 成员 | 用途 |
| --- | --- |
| `DataSpec ds_` | 规格 |
| `ByteBuffer fundamental_bytes_` | `kInt/kFloat/kImage` 的连续原始字节 |
| `MultiByteBuffers bytes_table_` | `kString/kBytes` 的逐元素字节 |
| `size_t value_size_` | 有效元素数 |
| `Time last_modify_time_` | 最后修改时间 |
| `atomic_uint64_t version_` | 数据版本，每次成功写入递增 |
| `mutable shared_mutex io_mutex_` | 保护值语义读写；写独占、读共享 |

构造时若为定长数组，按 `arry_size * 基础元素字节数`（int/float 4、ImageData 的 sizeof、bool 1）预分配 `fundamental_bytes_`，或 `resize` `bytes_table_`。

**并发契约**：所有返回值的读接口（`getXxxValue`、`getAllXxxValues`、`valueSize`、`dataSpec`、`lastModifyTime`、`serializeToBytes`）持共享锁；所有写入接口持独占锁并在成功后递增版本。`DataBufferSnapshot` 在锁内一次性拷贝底层字节与版本，之后与源解耦，其取值接口全部返回值而非裸指针，适合跨阶段持有。`getXxxPointer`、`getStringValue`、`getAllBytesValues` 返回裸指针/引用，锁无法覆盖其生命周期，**仅可在阶段屏障内使用**（同一时刻只有一个生产者写该缓冲）。

类型化 API（均先校验类型与索引，失败记 `AGV_LOG_ERROR` 并返回空/`nullopt`）：

- 整型：`setIntValue / getIntValue / getIntPointer`
- 浮点：`setFloatValue / getFloatValue / getFloatPointer`
- 图像：`setImageValue / getImageValue / getImagePointer`（借用视图，`getImageValue/getImagePointer` 已 `[[deprecated]]`）；`setImageValue(const ImageHandle&) / getImageHandle`（自持有像素所有权）
- 字符串：`setStringValue / getStringValue`（借用指针）/ `getStringValueCopy`（值拷贝）/ `getAllStringValues`
- 字节：`setBytesValue / getBytesValue / getAllBytesValues`（借用引用）/ `getAllBytesValuesCopy`（值拷贝）
- 其他：`resize`（仅动态数组）、`erase`、`valueSize`、`updateModifyTime / lastModifyTime`
- 版本与快照：`version()`、`snapshot()` → `DataBufferSnapshot`（`version/valueSize/dataSpec/getXxxValue/getImageHandle`，全部返回值语义）

**借用访问器**：`getXxxPointer`、`getStringValue`、`getAllBytesValues`、`getImageValue` 返回内部存储指针/借用视图，不持锁跨调用；需要跨线程或跨阶段持有的字符串/字节请用 `getStringValueCopy`、`getAllBytesValuesCopy` 或 `snapshot()`，图像请用 `getImageHandle`。内部生产调用已迁移到值拷贝/句柄接口；这些旧访问器已标记 `[[deprecated]]`（保留源码/二进制兼容，计划下个主版本删除），新代码不得再调用。

**图像所有权**：`ImageHandle{ImageData view, shared_ptr<void> owner}` 让像素与 owner 一起存活；`getImageHandle()` 在同一读锁内取出 ImageData 与 owner，句柄复制/移动共享所有权，适合跨阶段或跨线程持有。旧的 `getImageValue()/getImageValue(snapshot)/getImagePointer()`（已 `[[deprecated]]`）仍返回借用视图，只能在阶段屏障内、源 Buffer/Snapshot 存活时即时读取。像素数据不进入拓扑帧，序列化仍只保存元数据（或显式 `serializeImagePixels` 载荷）。

## 5.3 两类引脚

| Pin | 数据缓冲 | 上游引用 | 下游登记 | 持久化 |
| --- | --- | --- | --- | --- |
| `SinkPin` | 引用 + 可选 `DataBuffer fallback_` | `SourcePin* source_` + `PinKey source_key_` | — | 仅元数据（spec/alias/optional） |
| `SourcePin` | `DataBuffer data_buffer_`（运行时值） | — | `vector<SinkPin*> sinks_` | 仅元数据；**数据缓冲不落盘** |

- 两者**互不继承**，各自直接持有 `DataSpec spec_`、`String alias_`，通过 `spec()/alias()` 读取、`setAlias()` 写入；仅 `SourcePin` 另持有 `Tool* owner_`，`owner()` 只读，`setOwner()` 私有且仅 `Tool` 可设置。
- SinkPin：`optional_` 标记可选；`bind/unbind` 管理上游绑定；`setDefaultValue` 安装 fallback，`dataBuffer()` 已绑定读上游、未绑定读 fallback（配置项既可写死也可被上游驱动）。
- SourcePin：`attach`（去重追加）、`detach`、`detachAll`、`sinks`、`mutableDataBuffer/dataBuffer`。
- 配置值不是引脚：见 `ToolProperty`（`tool_property.h`），由 Tool 声明并独立成帧段，详见 [领域模型 3.7.1](domain-model.md)。

## 5.4 连接建立流程

连接入口：`Tool::connect(const PinKey& sink_key, SourcePin* source)`（传 nullptr 断开）。源工具与目标工具分属不同宿主 Process 时当前会被拒绝（跨过程连接不参与调度/持久化）；`connect` 与配置写入在宿主结构锁内重新检查执行状态。

1. `sealPinLayout()` 封闭布局；通过 `getSinkPin(sink_key)` 找到目标 SinkPin（不存在则报错返回 false）。
2. 传入 `nullptr` 时执行 `unbind()` 解除绑定并失效执行计划，返回 true。
3. 否则反查源引脚所属工具以确定 `source_key`（源引脚无归属则拒绝）。
4. **数据规格兼容校验**：`sink.spec.compatibleWith(source.spec)`，不兼容直接返回 false，且**保留原有绑定**（先校验、后改绑定）。
5. `sink_pin->bind(source, source_key)`：SinkPin 内部先 `detach` 旧源、再 `attach` 新源，并失效执行计划。

数据交换方式：下游工具在 `requestOutputData(scope)` 中经 `getSinkPin(key)->dataBuffer()` 读取生效数据缓冲（已绑定读上游、未绑定读 fallback；需"必须绑定"时仍可检查 `source()`）。写入侧由 `SourcePin::mutableDataBuffer()` 提供。

## 5.5 类型兼容校验

分两级：

- **建边时**：`Tool::connect()` 对单条边先做 `sink.spec.compatibleWith(source.spec)`，不兼容直接返回 false 并保留原有绑定（见 5.4）。
- **运行前**：`Tool::checkPinDataCompatible()` 再遍历 `sink_pins_` 做整工具闸门：
  - 跳过 `optional()` 的输入 Pin。
  - 必选 SinkPin 必须 `source()` 非空，否则 `AGV_LOG_WARN` 并返回 false。
  - 用 `inputSpec.compatibleWith(outputSpec)` 校验规格一致。

## 5.6 执行计划与并行层

`Process::execute` 进入工具循环前基于 `Tool::collectSinkLinkages()` 编译并缓存分层计划（`core/stable_topology.hpp` 的稳定分层 Kahn）；有环直接拒绝，不执行任何工具。Pin 直连是唯一运行时真相源，已删除 `RelationshipNetwork`/`DirectedGraph`，不维护额外依赖图对象。

- `ProcessRunMode::kTopological`（默认）按依赖拓扑序串行执行工具。
- `ProcessRunMode::kConfiguredOrder` 保留按配置顺序执行的逃生口，不建图。
- `ProcessRunMode::kParallelLayers` 将计划层提交给 `Engine::runBatch` 并发执行，等待该层全部完成后才进入下一层：
  - **同层无写冲突**：每个 SourcePin 只属于一个工具，同层工具互不依赖；多个消费者并发读同一上游缓冲由 DataBuffer 共享锁保护。
  - **层间 happens-before**：future 完成建立跨阶段同步。
  - **失败不短路**：同层所有工具都会执行，异常被隔离并记录，最终聚合失败状态；每层开始前检查取消/超时。
- 限制：工具若通过 Pin 之外的共享状态（全局变量、外部设备）互相通信，框架无法从执行计划推断依赖，需由调用方保证同层无此类冲突。

## 5.7 数据流示意

```
Tool A                            Tool B
  SourcePin("Result")              SinkPin("Source")
   ├─ DataBuffer[0..n]  <──source_ ─────┐
   └─ sinks()  ─────────attach─────────┘
                          source_key = "Result"
```

- 上游写：`A.getSourcePin("Result")->mutableDataBuffer().setXxxValue(...)`。
- 下游读：`B.getSinkPin("Source")->dataBuffer().getXxxValue(loc)`（fallback 见上）。
- 断开：`connect(key, nullptr)`，会同时清理双向引用。
