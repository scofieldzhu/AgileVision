# core 模块

框架核心层，命名空间 `agv::core`（公共类型在 `agv` 根），编译为 `agile_vision.core` SHARED 库，PUBLIC 依赖 basic。

## 文件清单（43 个，含 CMakeLists.txt）

| 分类 | 文件 |
| --- | --- |
| 基础定义 | `core_typedef.h`、`core_export.h`、`serialization_frame.h`、`execution_scope.h/.cpp`、`tool_linkage.h` |
| 数据层 | `data_spec.h/.cpp`、`data_buffer.h/.cpp`、`global_variable.h/.cpp` |
| Pin 层 | `pin_desc.h`、`sink_pin.h/.cpp`、`source_pin.h/.cpp` |
| 工具层 | `tool.h/.cpp`、`property.h/.cpp`、`tool_factory.h/.cpp`、`tool_metadata.h/.cpp` |
| 流程层 | `process.h/.cpp`、`procedure.h/.cpp`、`solution.h/.cpp`、`process_manager.h/.cpp`、`process_runner.h/.cpp` |
| 调度层 | `engine.h/.cpp`、`relationship_network.h/.cpp`、`directed_graph.hpp` |
| 持久化层 | `topology_codec.h/.cpp` |

## 核心类职责速查

| 类 | 关键职责 | 详见 |
| --- | --- | --- |
| `Solution` | 顶层容器，持有 Engine 与多个 Procedure，`run()` 为运行入口 | [领域模型](../02-architecture/domain-model.md) |
| `Procedure` | 持有一个根 Process，决定同步/异步提交 | 同上 |
| `Process` | 持有 Tool 列表，`run()` 按序执行并支持中断 | 同上 |
| `Engine` | 线程池调度，commit/syncRun/wait/cancel/exist | [执行引擎](../02-architecture/execution-and-scheduling.md) |
| `Tool` | 抽象工具基类，Status Pin 状态机，Pin 兼容校验 | [领域模型](../02-architecture/domain-model.md) |
| `ToolFactory` | 动态加载工具 DLL 或注册进程内构造器，供反序列化重建工具；类布局校验、ABI 协商与元数据发现 | [序列化体系](../02-architecture/serialization.md) |
| `ToolMetadata` / `PinMetadata` / `PropertyMetadata` | 值语义元数据（UI 配置界面数据源），由 C ABI `ToolMetaC`（v3 含属性数组）立即拷贝得到 | [扩展指南](../05-development/extension-guide.md) |
| `Process` 子图 | Process 聚合子 Process 列表（appendChild/findChild，`shared_ptr` 共享持有），工具按 iid 引用 | 同上 |
| `ProcessRunner` | 子过程统一执行入口：同步/异步提交、等待、按 iid 查找 | [执行引擎](../02-architecture/execution-and-scheduling.md) |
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
5. **编译期可切换序列化**：`SerializePolicy` 当前走二进制协议，PB 后端预留。

## 已发现的问题

- `relationship_network.cpp` 中 `if(sink_links)` 分支曾误写 `source_links->push_back`，已修正。
- `Process::setParentProcess` 维护子过程回指父 Process 的反向指针，增删子过程时需成对维护。
- 全局变量的序列化为空实现；Pin 连接关系未持久化。详见 [序列化体系](../02-architecture/serialization.md) 与 [已知问题](../06-reference/known-issues.md)。
