# 架构与实现复审（2026-12-18）

> 范围：`source/agile_vision`（basic / system / graphics / core / package / sample_tool / smoke_test）及 `docs/02-architecture`、`docs/03-modules`、`docs/05-development`、`docs/06-reference`；同时核对 toolbox 逻辑插件与 core 插件契约的衔接。Studio QML/UI 未做逐行审查。
> 方法：静态阅读 + 与现有构建/测试配置交叉核对；未做动态复现。文中“待确认”表示设计意图尚未在文档中明确。

## 1. 总体判断

第 45–54 组已经补上结构锁、严格单父树、单引擎约束、插件工厂校验、序列化辅助统一、测试三目标与 `/W4 /WX` 等主要缺口。当前未发现常规单线程路径上确定性的内存破坏，剩余问题主要集中在四类：

1. 并发“检查后执行”竞态（配置门禁、树操作）；
2. 执行期间对象生命周期与停止语义（Engine/Process、stopLoop、子过程）；
3. 反序列化对畸形输入的健壮性与失败原子性；
4. 文档、测试与 CI 覆盖落后于实现。

## 2. 高优先级

### 2.1 执行期配置写入门禁是非原子检查（TOCTOU）

`Tool::canModifyConfiguration()` 仅读取宿主过程的 `isExecuting()` 后返回：属性/名称/回调 setter 随后直接修改，不持宿主结构锁，也不在锁内重新检查；`Tool::connect()` 虽然随后拿宿主结构锁，但执行状态检查在锁外，持锁后没有重新校验。

- 证据：`source/agile_vision/core/tool.cpp:77-93`、`:143-154`、`:591-611`；执行登记位于 `process.cpp:188-199`。
- 影响：写线程通过检查后执行线程启动，仍可产生属性/Pin 绑定与执行并发读写，破坏第 47 组门禁承诺。
- 建议：配置写入统一在宿主结构锁内重新检查 `active_runs_` 后再修改；`connect` 需处理上游工具所在过程；补充屏障控制的并发测试。

### 2.2 Engine 循环停止与 Process 生命周期存在死锁/UAF 风险

`Engine::startLoop` 使用独立线程，每轮 `commit + result.get()`；`stopLoop()` 会 join 循环线程，只排除了循环线程自身，未排除 Engine 工作线程/结果回调调用。工作线程调用 `stopLoop` 会与循环线程等待本轮完成形成互等；单线程池下回调线程调用也可能因循环线程进入下一轮而卡死。循环间隔 `sleep_for` 不可中断；`Work`/`LoopSession` 只保存裸 `Process*`，Process 被销毁或从树上移除后异步任务可能访问悬垂指针；在循环线程中销毁 Engine 会 detach 后继续访问 `this`。

- 证据：`engine.cpp:45-70`、`:311-408`、`engine.h:119-133`。
- 建议：识别本 Engine 工作线程/循环线程，工作线程调用 stopLoop 时改为异步停止；用 `condition_variable` 替代间隔 sleep；明确并测试 Process 存活契约，结构操作检查子树执行状态。

### 2.3 Process 树访问与生命周期约束不完整

- `~Process()` 为空：子过程由 `shared_ptr` 持有且可被外部保留；父过程销毁后子过程的 `parent_` 悬垂，`getRoot()`、递归 `findChild` 可能访问失效内存。
- 公开 `begin()/end()` 直接暴露 `tools_` 迭代器；`findTool(Tool*)`、`existsTool()`、`sizeOfTools()`、`sizeOfChildren()`、`child()`、`parent()`、`alias()` 未使用已有结构锁/树锁；`alias()`/`Tool::name()` 返回成员引用。与 `process.h:157-159` “const 快照读取也用它”的注释不一致。
- `appendChild` 不拒绝正在执行的子过程；`removeChild`/`clearChildren` 只检查直接子过程的 `isExecuting()`，未检查子孙；执行中的孙过程可能随子树移除/释放。
- `findChild`/`findTool` 持锁返回裸指针，锁释放后的生命周期没有保证。

- 证据：`process.cpp:49-107`、`:539-578`、`process.h:55-105`。
- 建议：析构时解除子过程父指针；结构操作检查整棵子树的执行状态；提供返回拷贝的工具/子过程快照 API，逐步收紧迭代器与引用返回；文档写清线程安全/生命周期契约。

### 2.4 拓扑反序列化存在无上限预分配与“半更新”失败路径

- `ReadProcess` 在验证前直接 `tool_frames.reserve(tool_count)`；`ReadTool` 在验证前直接 `bindings->reserve(link_count)`。计数来自帧内 `uint32` 且不受剩余字节约束，畸形帧可触发超大分配；`reserve` 异常未在 `loadBytes` 边界捕获，违背“失败返回 0”。
- `ReadProcess` 先把原有工具移出，再逐个构造/解析；`ReadTool` 在完整解析前写入 iid/name/Pin/属性。后续任何一步失败时，调用方对象已半修改或工具被移空；仅头文件声明“不做承诺”，Studio 打开损坏工程时难以安全恢复。

- 证据：`topology_codec.cpp:274-286`、`:348-395`、`:438-455`、`:539-546`；`topology_codec.h:57-60`。
- 建议：为工具数/Pin 数/连接数增加上限或与剩余字节的最小记录长度校验；公共 `Read` 捕获异常；先完整解析验证再应用（事务式加载）；补超大计数与失败后旧对象保持可用的测试。

## 3. 中优先级

### 3.1 跨过程连接与 iid 唯一性缺少约束

`Tool::connect()` 不限制源/目标位于同一 Process，但 `Process::compileExecutionPlanLocked` 只对当前过程工具排依赖（过程外生产者被忽略），`TopologyCodec::ReadProcess` 也只在当前过程工具中解析 `source_iid`。跨过程 Pin 连接可建立，却不参与调度、保存/加载无法复原。若设计不允许，应在 `connect` 拒绝并写入文档；若允许，需要跨过程调度与编码方案。
`appendTool`/`appendChild` 只检查指针重复，不检查 iid 重复；而 `findChild`、Pin 绑定、`RelationshipNetwork` 顶点键、等待工具都按 iid 定位。重复 iid 会静默命中错误对象/连接。

### 3.2 DataBuffer / ImageData 借用指针模型

文档已说明裸指针/引用只在阶段屏障内有效，但 `getImageValue()` 返回的 `ImageData` 像素指针由 `DataBuffer`/`DataBufferSnapshot` 的 owner 表保活，值本身可悬垂；`getIntPointer/getImagePointer/getStringValue/getAllBytesValues` 返回内部存储指针/引用，锁无法覆盖其生命周期。建议增加自持有所有权的图像句柄，逐步弃用裸指针 API。

### 3.3 插件边界防御不足

`GetToolClsID` 返回值未检查空指针；插件 C ABI 函数抛出异常会跨 DLL 边界传出且 `loadToolFile`/`createTool` 未捕获；`ToolFactory` 的递归锁覆盖插件加载、探针构造和 `createTool`（执行插件构造器）；注册 creator 返回工具未校验 clsid。

### 3.4 Engine / 结果表边界行为

`Engine(0)`/`ThreadPool(0)` 在 Release 下仅在 debug `assert`；跨引擎互斥在 submit 与 execute 分两处检查，可能出现两个 commit 都成功、其中一个在 execute 阶段失败；`submit` 入队失败回滚时未恢复 `lastWorkId`；`last_engine_` 裸指针存在地址复用 ABA；结果表 4096 条淘汰会使 `process_run_control::Wait` 对已成功完成但结果被淘汰的过程返回 `kNotFound`；循环默认零间隔且失败继续，可能空转。

### 3.5 RelationshipNetwork 与 Process 执行计划重复

`Process::compileExecutionPlanLocked` 已直接基于 `collectSinkLinkages()` 做稳定 Kahn；`RelationshipNetwork` 保留另一套 Kahn 实现，生产代码不再调用，仅测试使用。文档仍声称执行前经由派生图判环。建议复用同一算法或删除/降级为测试辅助并修正文档。

## 4. 文档漂移

| 文档 | 过时内容 |
| --- | --- |
| `docs/03-modules/agv-toolbox.md`、`project-overview.md`、`system-architecture.md`、`AGENTS.md` | 写“8 个工具/工具插件”，实际 `tools/` 下 10 个逻辑工具（另有 string_operator、image_source） |
| `docs/02-architecture/dataflow-and-pins.md`、`type-model.md` | 写 `Tool::collectLinks()`（实际 `collectSinkLinkages()`）；写 Engine/Process 通过 `RelationshipNetwork` 编译计划，与实际不符 |
| `docs/03-modules/core.md` | “已发现的问题”仍列 GlobalVariable 序列化为空、Pin 连接未持久化、`SerializePolicy`、`Process::run` 等已删除/已修复内容 |
| `docs/02-architecture/execution-and-scheduling.md`、`glossary.md` | 仍引用 `Process::run()`、`SerializePolicy`；“commit 回调按值捕获过程别名”在 Engine 内没有对应实现 |
| `AGENTS.md` 第 10 节 | 硬编码“领先远端 4 个提交、未推送”，实际已推送 5 个；易变状态不应写死 |
| `known-issues.md` 11.5 | 仍写“含第 14–50 组”，历史记录已到第 54 组 |

建议补充“线程模型与生命周期契约”一节：哪些 API 可跨线程、哪些只能结构编辑窗口调用、Engine 对 Process 的存活要求、锁顺序、回调运行线程。

## 5. 测试与 CI

当前三个测试目标共 96 个测试函数、3 个 CTest 用例，以下仍缺测试：

- 配置写入/`connect` 与执行启动的并发竞态；`stopLoop` 在工具线程/回调线程的行为；销毁父过程/移除子树时子过程仍在执行；子过程在父过程析构后继续存活；
- 畸形拓扑帧超大计数、失败后旧对象保持可用；
- 跨过程连接、重复 iid、插件导出符号缺失/空 clsid/构造抛异常；
- ImageData 在缓冲区销毁/覆盖后的悬垂访问（ASan 可捕获，但 ASan 目前只跑 `agv_basic_test`）。

CI 只有 Windows；虽然代码含 `PLATFORM_LINUX` 分支，但没有 Linux 任务，也没有 TSan；ASan 仅覆盖 `agv_basic_test`；workflow 始终 `-SkipInstall`，安装头文件、导出目标与 `find_package(AgileVision)` 消费者没有 CI 验证；反序列化缺少 fuzz/property 测试；测试仍大量依赖固定 sleep/超时，`smoke_test.cpp` 约 1900 行、70 个测试函数。

## 6. 建议顺序

1. 配置门禁竞态与 Process 树访问/生命周期；
2. Engine `stopLoop` 死锁与 Process 生命周期契约；
3. 拓扑反序列化计数上限、异常边界与事务式加载；
4. 跨过程连接/iid 唯一性约束与测试；
5. 文档全量对齐 + Linux/TSan/install-consumer CI；
6. DataBuffer/ImageData 自持有所有权、插件边界加固，以及 GlobalVariable/Tool::clone/RelationshipNetwork/SerializePolicy 历史清理项。

## 7. 处理状态（2026-12-18）

- 高优先级 2.1（配置门禁 TOCTOU）、2.2（Engine 循环停止/生命周期契约）、2.3（Process 树访问与生命周期）、2.4（拓扑计数上限/异常边界/事务式加载）已在本轮修复，见 `change-history.md` 第 55–57 组；新增回归测试覆盖外部线程配置写入、工作线程 stopLoop、子过程存活、子树执行编辑拒绝、跨过程连接拒绝、超大计数、事务失败与无工厂复用。
- 3.3 插件边界（空 clsid、C ABI 异常隔离、creator clsid 校验、锁外构造）与 3.4 部分 Engine 边界语义（0 线程钳制、lastWorkId 失败回滚、Wait 完成标记）已在第 58–59 组修复。
- 3.2 DataBuffer/ImageData 所有权已在第 60 组提供 `ImageHandle`、`DataBuffer::getImageHandle/setImageValue` 与 `DataBufferSnapshot::getImageHandle`；旧的裸指针/引用访问器保留为借用视图并已注明。
- 3.5 RelationshipNetwork 与 Process 计划已在第 62 组统一到 `core/stable_topology.hpp` 的同一稳定分层 Kahn 实现。
- 3.2 剩余的字符串/字节借用访问器已在第 63 组补充值拷贝接口并迁移内部调用，原始指针/引用 API 仍保留为兼容借用视图。
- 3.4 的跨引擎提交/执行窗口已在第 64 组用过程级预占闭环，并补上 Engine 析构时排队工作的结果句柄满足与预占释放；`last_engine_` 地址复用 ABA 已在第 65 组用 `Engine::id()` 唯一身份闭环。通用 wait 淘汰语义与自身线程析构仍待处理；循环默认零间隔失败已由第 66 组补 10ms 退避。3.3 插件异常边界夹具已在第 67 组补齐，并修复插件入口异常跨 DLL 卸载时机导致的崩溃；静态元数据双写与其余 CI/测试项仍待实施；第 68 组已补齐 install 消费者验证并接入 Windows CI；第 69 组新增固定种子反序列化变异测试（DataSpec/DataBuffer/GlobalVariable/Process），CI 尚未接入 libFuzzer/Linux/TSan；第 70 组固定 Engine wait 淘汰语义并让自身线程析构 fail-fast（std::terminate）；第 71 组把插件静态元数据改为可选：未导出 GetToolMeta 时由探针反射并缓存，消除元数据双写；第 72 组把 DataBuffer 旧借用访问器标记 [[deprecated]] 并保留兼容窗口；第 73 组实现 SyncProcedureTool（ProcessIID + RunChildInline 同步子过程执行）；第 74 组加入 Linux/TSan 工作流与 ASan smoke 步骤，并补 Threads/dl 链接（Linux/TSan 首次远端结果待验证）；第 75 组将文档与 DataType 回退后的 kUnk 哨兵形式对齐；第 76 组按复审后续修复 agv_demo 的 Linux 构建阻塞、kToolLayoutVersion 升到 v10 覆盖宿主布局、Engine 析构回调与预占异常回滚、getImageValue 弃用并修正几处文档漂移；第 77 组继续收紧 name/alias 借用 API、补文档、清理 DirectedGraph/DbgTracker/clone/授权头与 DataBuffer codec helper。 第 78 组为标量数组增加 WriteScalarArray/ReadScalarArray，并把 DataBuffer int/float/bool 基础段与图像平面字段改为批量复制。 第 79 组把 Point2D/Point3D 拆到 point2.hpp / point3.hpp，graphics_typedef.h 保持聚合兼容。 第 80 组删除 point.h 并用 std::numbers::pi 取代 kPi。 第 81 组移除 PinDesc deprecated 并新增 ToolStatus 枚举。 第 82 组使 DataSpec 动态长度成为兼容通配。 第 83 组移除 DataSpec.subtype、把 major_type 改名 data_type，并新增属性 PropertyEditorHint。
- 3.1 的跨过程连接已在 `Tool::connect` 拒绝；iid 唯一性已在第 61 组闭环：工具 append/insert、子过程 append 合并与反序列化均拒绝重复 iid。
- 文档漂移项已同步工具数量、collectSinkLinkages、RelationshipNetwork 现状、Process 执行入口、移除 SerializePolicy 引用，并补充线程/生命周期契约（execution-and-scheduling §4.10、serialization 6.4.2）。
- 其余中低优先级项（DataBuffer/ImageData 所有权、插件边界、Engine 边界语义、RelationshipNetwork 统一、Linux/TSan/install CI、fuzz、测试文件继续拆分等）记录在 `known-issues.md`，尚未实施。
