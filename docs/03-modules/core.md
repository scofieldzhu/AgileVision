# core 模块

框架核心层，命名空间 `agv::core`（公共类型在 `agv` 根），编译为 `agile_vision.core` SHARED 库，PUBLIC 依赖 basic。

## 文件清单（38 个，含 CMakeLists.txt）

| 分类 | 文件 |
| --- | --- |
| 基础定义 | `core_typedef.h`、`core_export.h`、`serialization_frame.h`、`execution_scope.h/.cpp`、`tool_linkage.h` |
| 数据层 | `data_spec.h/.cpp`、`data_buffer.h/.cpp`、`global_variable.h/.cpp` |
| Pin 层 | `pin_desc.h`、`sink_pin.h/.cpp`、`source_pin.h/.cpp` |
| 工具层 | `tool.h/.cpp`、`tool_property.h/.cpp`、`tool_factory.h/.cpp`、`tool_metadata.h/.cpp` |
| 流程层 | `process.h/.cpp`、`process_run_control.h/.cpp` |
| 调度层 | `engine.h/.cpp`、`relationship_network.h/.cpp`、`directed_graph.hpp`、`stable_topology.hpp`（稳定分层 Kahn 公共实现） |
| 持久化层 | `topology_codec.h/.cpp` |

## 核心类职责速查

| 类 | 关键职责 | 详见 |
| --- | --- | --- |
| `Process` | 工程/子图的唯一容器：持有 Tool 列表与子 Process；执行由 Engine 驱动 | [领域模型](../02-architecture/domain-model.md) |
| `Engine` | 独立调度器：commit/startLoop/wait/cancel/getResult，不隶属于任何领域对象 | [执行引擎](../02-architecture/execution-and-scheduling.md) |
| `Tool` | 抽象工具基类，Status Pin 状态机，Pin 兼容校验 | [领域模型](../02-architecture/domain-model.md) |
| `ToolFactory` | 动态加载工具 DLL 或注册进程内构造器，供反序列化重建工具；类布局校验、ABI 协商与元数据发现 | [序列化体系](../02-architecture/serialization.md) |
| `ToolMetadata` / `PinMetadata` / `PropertyMetadata` | 值语义元数据（UI 配置界面数据源），由 C ABI `ToolMetaC`（v3 含属性数组）立即拷贝得到 | [扩展指南](../05-development/extension-guide.md) |
| `Process` 子图 | Process 聚合子 Process 列表（appendChild/findChild，`shared_ptr` 共享持有），工具按 iid 引用 | 同上 |
| `process_run_control` | 子过程运行控制命名空间：内联执行（RunChildInline）与按过程等待（Wait） | [执行引擎](../02-architecture/execution-and-scheduling.md) |
| `PinDesc` / `SinkPin` / `SourcePin` | 两类互不继承的端口 + 组合的描述值对象；Tool 以两张类型化字典持有 |
| `ToolProperty` / `PropertyDesc` | 工具属性：值容器 + 描述，独立于引脚表，按 `PRPS` 段持久化 | [数据流与引脚](../02-architecture/dataflow-and-pins.md) |
| `DataSpec`/`DataBuffer`/`DataBufferSnapshot` | 数据规格、带版本与读写锁的存储、值语义快照 | 同上 |
| `GlobalVariable` | `std::any` 全局变量（DT_BOOLEAN/INT/FLOAT/STRING） | — |
| `RelationshipNetwork` | 工具依赖有向图，支持判环 | [数据流与引脚](../02-architecture/dataflow-and-pins.md) |
| `ExecutionScope` | 一次执行的引擎/取消/截止时间/循环控制，显式下传 | [执行引擎](../02-architecture/execution-and-scheduling.md) |
| `TopologyCodec` | 拓扑帧编解码：魔数/版本/段/上限/兼容分支都在这里；领域对象只保留 `serializeToBytes/loadBytes` 门面 | [序列化体系](../02-architecture/serialization.md) |

## 复合结构与工具函数

`core_typedef.h`（`namespace agv::core`）定义：

- `enum class DataType`：`kInt/kFloat/kString/kBytes/kImage/kBool`（显式数值 1..6，0 为非法位 `kInvalidDataType`）。
- `enum class PinDirection`：`kIn/kOut`；属性不是引脚，不在此枚举内（帧内记录类型见 `serialization_frame.h` 的 `kPinRecord*`）。
- `using PinKey = std::string`、`WkId = uint32_t`、`WkIdList`、`kNullId = 0`。
- `IsValidDataType(DataType)`、`IsFundamentalType(DataType)`、`GetFundamentalTypeSize(DataType)`、`kInvalidDataType`。
- core 各类的前向声明与指针别名（`ToolUPtr/ToolPtr/ProcessPtr` 等）放在 `agv::core`；`ToolUPtr = unique_ptr<Tool, ToolDeleter>`。

## 值得关注的实现细节

1. **递归聚合**：Process → {Tools}（组合）∪ {子 Process}（聚合）形成树，`findChild(iid, recursive)` 递归下钻，`getRoot()` 沿 `parent()` 向上回溯。
2. **插件化**：Tool 抽象 + ToolFactory 动态加载，DLL 销毁函数作 `ToolDeleter` 删除器。
3. **弱引用数据流**：Pin 间通过裸指针互连，共享 DataBuffer，低拷贝。
4. **协作式取消**：`Engine::cancel` 取消 Work 的共享 `AbortToken`，由 `Process::run` 按 `ExecutionScope` 检查。
5. **序列化后端固定**：当前为内嵌 proxy/拓扑帧二进制协议；`SerializePolicy` 已删除，Protobuf 仅保留契约，接入规划见 `package` 模块。

## 已发现的问题

历史修复（含 `relationship_network.cpp` 的 `sink_links` 分支、Pin 连接持久化、GlobalVariable 序列化、active child 清理等）见 [变更与重构历史](../06-reference/change-history.md)。当前剩余项的完整评估（DataBuffer/ImageData 借用指针、跨过程/iid 约束、插件边界、RelationshipNetwork 与 Process 计划重复等）见 [架构与实现复审（2026-12-18）](../06-reference/architecture-review-2026-12-18.md) 与 [已知问题](../06-reference/known-issues.md)。
