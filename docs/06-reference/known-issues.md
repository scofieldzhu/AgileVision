# 已知问题与技术债

本文汇总源码阅读中发现的实现缺口、疑似缺陷与演进方向。**“疑似”项为基于源码的推断，需在实际修改前复核**。

## 11.1 占位与未实现

| 项 | 位置 | 状态 |
| --- | --- | --- |
| `package` | `package/` 下 `package.h/.cpp` | 仅 MIT 许可证头，无类定义（原 `bytes_writer`/`compressor` 空壳已删除） |
| `SyncProcedureTool` | `agv_toolbox/tools/sync_procedure/logic/` | 占位（无实现），clsid 待确认 |
| `protobuf_generate()` | `package/CMakeLists.txt` | 未接入，5 个 .proto 仅作契约 |

## 11.2 序列化缺口

| 项 | 说明 |
| --- | --- |
| Pin 连接未持久化（已修复） | 拓扑帧已记录全部 Pin 规格与输入引脚绑定表，加载时经 ToolFactory 重建工具后统一重连，详见 11.5 第 10 组 |
| 协议平台相关（已修复） | 拓扑帧与底层 Proxy 帧均统一小端并带魔数/版本/长度上限；`ImageData` 仅序列化元数据，不写入进程内指针 |

## 11.3 疑似逻辑缺陷（待核实）

| 项 | 说明 |
| --- | --- |
| `DirectedGraph::existArc` 依赖 `VKT::empty()` | 更换 key 类型时需保证有 `empty()` 成员（默认 string 满足） |

## 11.4 遗留与待收敛

| 项 | 说明 |
| --- | --- |
| 图网络未联动（已收敛） | 已确立 Pin 直连为唯一运行时真相源；`RelationshipNetwork::buildFrom()` 在每次 `Procedure::run()` 前从 Pin 连接即时派生依赖图并判环，检测到回路时拒绝执行。旧的基于图网络的兼容校验代码已随引脚去继承化删除（历史见 git），拓扑调度由 `runInTopologicalOrder()` / `runInParallelLayers()` 承担 |
| `_AUTO_FUNC_TRACK_` 宏 | 调试跟踪宏仍在使用，按规范逐步收敛（注释/命名/日志） |
| 授权头 Ratel 字样 | 部分文件头的 MIT 授权注释仍含 Ratel 字样（历史文本，与外部依赖无关） |
| `Tool::clone()` 基类实现 | 默认返回 `nullptr`，由需要的派生类重写；基类无法通用复制派生行为与引脚连接 |
| 全角文档路径 | 内嵌源码授权条款需对外分发前确认（Ratel 源码副本） |

## 11.5 已修复的问题（记录备查）

- 外部 Ratel 依赖已清零，源码按模块并入主源码树。
- `dynamic_library_loader.h` Linux 分支 `dlsym` 缺右括号（编译错误）已修复。
- `relationship_network.cpp` 的 `sink_links` 分支误写 `source_links->push_back` 已修正。
- vcpkg spdlog 与手写 `SPDLOG_USE_STD_FORMAT` 冲突导致 LNK2001，已移除相关定义。
- 头文件 `#pragma once`、命名空间缩进、控制流大括号、日志直调等规范问题已全量整改，检查器零违规。
- 导出宏命名已统一为 `AGV_` 前缀：`RATEL_BASIC_API`/`RATEL_GEOMETRY_API`/`RATEL_SYSTEM_API` 及底层 `RATEL_WIN_DLL_*`、`RATEL_EXTERN_C_*`、`RATEL_*_EXPORTS` 全部改为对应 `AGV_` 宏，`RATEL_BASIC_API` 与既有 `AGV_BASIC_API` 合并。
- 内存与并发（高危）：`DataBuffer::setStringValue` 的 `safe_size` 现真正用于截断写入并按需扩容；`syncRunProcess` 空指针解引用已修正；`Engine` 工作表全部访问改为加锁并消除 `exist()`/`operator[]` 竞态，回调在锁外执行且 promise 先于回调满足；线程池成员改为最后声明，保证析构时先 join 在途任务，并捕获任务异常避免 `std::terminate` 与等待方挂起；`ProcessManager::removeProcess(iterator)` 在失效前复位 manager。
- 反序列化边界：`DataSpec::loadBytes` 现回填三元组；`DataBuffer::loadBytes` 补齐游标推进、尾部长度字段校验并将 `value_size` 限制为容器实际容量；`VecProxy`/`DictProxy`/`StringProxy` 增加长度上界、游标推进与无符号回绕防护；`DirectedGraph::addVertex` 条件反转已修正。
- 第 2 组：`Tool::connect` 现正确登记消费者引脚（`{sink_pin}`）且连接成功返回 `true`；`ToolPin` 增加 `owner_` 反查（该基类已在第 14 组移除），补齐 `SourcePin::clear`/`removeConsumeTool` 与 `RelationshipNetwork::breakRelationship` 实现；`Line`/`Circle` 改用静态 `SerializeToBytes`/`LoadBytes` 并回填成员，几何模板可正常实例化；`ProxyCombine::LoadBytes` 返回值补齐第二段字节；`ToolFactory` 删除器捕获 loader 的 `shared_ptr`，DLL 生命周期不短于其创建的 Tool。
- 第 3 组：六个 `*_export.h` 补齐非 Windows 空定义；线程池 `stop_` 改原子、任务加异常边界、析构安全 join；序列化宏统一为 `AGV_SERIALIZER_PROXY`/`AGV_SERIALIZER_PB` 并接入 CMake 选项 `AGV_SERIALIZER_BACKEND`；`solution.cpp` 的占位 iid `"xxx"` 改为空串；`CMakeUserPresets.json` 移出版本控制、提供无硬编码模板；接入 CTest 与非交互冒烟测试 `agv_smoke_test`；`test` 目标改名 `agv_demo` 以避开 CTest 保留字。
- 第 4 组：CMake 新增 `install(EXPORT AgileVisionTargets)` 与 `AgileVisionConfig(.Version).cmake`，消费者可 `find_package(AgileVision CONFIG)` 链接 `AgileVision::*`；占位模块 package 以 `NO_EXPORT` 排除导出（无 import lib）。
- 第 5 组：`GlobalVariable::serializeToBytes/loadBytes` 补全四种类型的二进制持久化（类型头 + 定长标量/字符串长度前缀），`loadBytes` 校验类型枚举、逐字段边界与畸形输入并返回消费字节数；四个 `getXxxValue` 改用 `std::any_cast<T>(&value_)` 指针式检测，类型状态不符时安全返回 `nullopt` 而非抛 `bad_any_cast`；`ArrayX::operator[]` 补齐负索引下界检查。冒烟测试新增 4 类用例覆盖往返、畸形输入与负索引。
- 第 6 组（P0 架构优化）：`Process::run()` 由 `s = s && t->run()` 改为显式循环聚合，消除首个工具失败后短路跳过后续工具的问题；`Process::interrupt_` 改为 `std::atomic_bool`，消除 `cancel()` 与 `run()` 跨线程数据竞争；新增 `Tool::collectLinks()` 与 `RelationshipNetwork::buildFrom()`，`Procedure::run()` 执行前从 Pin 连接派生依赖图并判环，发现回路即拒绝运行。冒烟测试新增 3 个用例（失败不短路、中断复位、环检测）覆盖上述改动。
- 第 7 组（P1 第一阶段）：`RelationshipNetwork::topologicalSort()` 以 Kahn 算法输出依赖顺序，`buildFrom` 增加递归开关；`Process::runInTopologicalOrder()` 提供按依赖顺序执行的新入口（默认 `run()` 保持配置顺序不变）。新增 `ProcessRunner` 统一子过程同步/异步执行、等待与查找，`StringProcessTool`/`WaitProcessTool` 改用该入口，修复前者 `runContext()` 按值拷贝导致 work_id 写入副本的问题。冒烟测试新增 3 个用例（拓扑顺序、有环拒绝、ProcessRunner）。
- 第 8 组（P1 结果契约）：新增 `WorkResult{work_id, success, cancelled, error, elapsed}`，由 `promise<WorkResult>`、`ResultCallback` 与 `getResult()` 共同承载；旧 `FinishCallback` 重载保留兼容。`syncRunProcess()` 现返回 `Process::run()` 的真实结果而非恒为 true；`WaitResult` 新增 `kNotFound`，区分“从未提交”与“已完成但工作表已清理”，完成结果登记到有上限的 `completed_results_`；`cancel()` 额外标记 `cancelled`。`Solution` 新增 `run(bool)`、`waitAll()`、`cancelAll()`、`getWorkResult()` 聚合接口；`Procedure` 异步回调按值捕获别名，消除悬垂 this。冒烟测试新增 4 个用例（同步失败传播、结果回调与查询、未提交判定、Solution 聚合），现有 40 个用例全通过。
- 第 9 组（P1 数据流并发）：`DataBuffer` 增加 `shared_mutex` 读写保护、`atomic_uint64_t version_` 与 `snapshot()`；新增值语义 `DataBufferSnapshot`（构造时锁内拷贝，取值返回值而非裸指针），裸指针/引用 API 的生命周期约束为"仅在阶段屏障内使用"。`RelationshipNetwork::topologicalLevels()` 按 Kahn 分层，`Process::runInParallelLayers()` 同层 `std::async` 并行、层间 future 屏障，保留失败不短路与原子中断。冒烟测试新增 4 个用例（快照隔离、版本递增、分层并行依赖顺序、并行失败聚合），现有 48 个用例全通过。
- 第 10 组（P2 拓扑序列化）：新增 `serialization_frame.h` 小端版本化帧（12 字节头 magic/version/payload_size，字段长度前缀 + 上限校验）。`Solution/Procedure/Process/Tool` 整链改为帧格式：工具帧含 clsid、全部 Pin 规格与输入引脚绑定表；`Process::loadBytes(buffer,size,factory)` 经 `ToolFactory` 重建工具、恢复 PropPin 值与 Pin 连接（`PropPin` 已在第 15 组由属性取代）。新增 `ToolFactory::registerCreator()` 支持进程内类型注册；补齐 `Process::setAlias()` 缺失定义。旧双参数 loadBytes 保留（factory 为空时复用已有工具）；旧无魔数方案文件不做自动迁移。冒烟测试新增 3 个用例（拓扑往返、Solution 往返、畸形帧/版本/魔数拒绝），共 64 项断言全通过。
- 第 11 组（P2 插件 ABI 元数据）：新增 `core/tool_metadata.h/.cpp`，定义 POD 结构 `PinMetaC`/`ToolMetaC` 与值语义 `PinMetadata`/`ToolMetadata`。`ToolFactory::loadToolFile()` 可选解析 `GetToolABIVersion`（缺失按 v1 兼容，未来版本拒绝加载）与 v2 必需的 `GetToolMeta`（clsid 一致性、版本一致性、pin_count 上限 256 校验），元数据立即拷贝为值语义结构，插件缓冲可安全复用。`Tool::pinMetadata()` 反射全部引脚（含基类 Status），`ToolFactory` 新增 `registerMetadata/getToolMeta/getAllToolMetas/getToolAbiVersion`，查询优先级为显式注册 > DLL v2 > 临时实例反射。冒烟测试新增 3 个用例（版本协商、C ABI 拷贝与畸形拒绝、元数据发现），共 86 项断言全通过。
- 第 12 组（P2 子过程树拓扑帧）：工具帧尾部追加带 magic（PCGM）的可选子过程段，递归嵌入 Process 帧，任意层级 `Tool → ProcessManager → Process` 树均可完整往返；加载时按 clsid 工厂重建子过程工具并恢复 active_iid 与 manager 回指。新增 `TopologyContext` 限制深度 16 层、节点 256，序列化/反序列化双向拒绝超限。修复 `ProcessManager::removeProcess(iterator)` 先 erase 后解引用失效迭代器的 UB，新增 `clear()` 供重建使用。冒烟测试新增 2 个用例（两级嵌套往返、超深拒绝），共 105 项断言全通过。

- 第 13 组（P2 底层字节流收尾）：新增 `basic/portable_stream.h`，为 Proxy 字节流统一 12 字节帧头 `[magic][version][payload_size]` 与小端标量编码（浮点经 `bit_cast`）。`StringProxy/ArrayX/ElementProxy/VecProxy/DictProxy/Rect` 全部改为帧格式，校验魔数、版本、载荷长度与帧内尾部剩余；`DataSpec` 随之升级。`DataBuffer` 增加 `DATB` 帧，int/float 按小端逐元素编码，`ImageData` 只保存元数据（type/channel/bits/width/height/size），加载后 `data` 置空；`GlobalVariable` 增加 `GLBV` 帧，类型头与标量均小端编码。冒烟测试新增 7 个用例，共 116 项断言全通过。

- 第 14 组（类型体系：引脚去继承化）：删除抽象基类 `ToolPin` 与 `ConsumeInfo`，`SinkPin`/`SourcePin`/`PropPin` 改为三个**互不继承**的独立类，公共描述（规格/别名/弃用/所属工具）由值对象 `PinDesc` 组合持有，统一经 `pin->desc()` 读取。`Tool` 的异构 `map<PinKey, shared_ptr<ToolPin>>` 拆为 `sink_pins_`/`source_pins_`/`prop_pins_` 三张类型化字典：查找从"线性扫描 + `getPinType()` 判定 + `dynamic_cast`"降为一次 `map::find`，core 内 `dynamic_cast` 由 8 处降为 0，`getPinType()` 虚函数删除（`PinType` 仅保留为帧内判别值与元数据分类）。`ConsumeInfo` 由 `SourcePin::sinks()`（`vector<SinkPin*>`）取代，`addConsumeInfo/removeConsumePin/clear` 更名为 `attach/detach/detachAll`；`PropPin` 移除无调用方的 `bindSourceRef/unbind/sourceRef` 死接口（第 15 组已删除该类）。顺带修复两处缺陷：`checkPinDataCompatible()` 现在跳过 `deprecated` 输入（原先弃用引脚既不可连接又必须绑定 source，永远无法通过校验）；`Tool::run()` 对 Status 引脚做空判（弃用标记可经帧持久化置位，原实现会空指针解引用）。拓扑帧布局保持不变，旧方案文件仍可读；`tools/style_check.py` 零违规，Release/Debug 双配置构建与冒烟测试通过。

- 第 15 组（属性体系：`PropPin` → `ToolProperty`）：删除 `PropPin`，新增 `core/property.h/.cpp` 的 `PropertyDesc`（spec/alias）与 `ToolProperty`（描述 + DataBuffer 值）。属性不再是引脚：`Tool` 以 `map<PinKey, unique_ptr<ToolProperty>>` 独立持有，子类通过 `declareProperty()` 声明、以 `propertyInt/Float/String/Strings` 与 `setProperty*` 读写，`propertyMetadata()` 与 `pinMetadata()` 分表供 UI 使用。帧格式升级为 v2：引脚表只含 input/output，属性改由尾部 `PRPS` 段承载；读取端接受版本区间 `[1,2]`，v1 旧帧里的 `kProp` 引脚记录在加载时自动迁入属性表（新用例覆盖迁移与版本容忍）。ABI 升到 v3：`ToolMetaC` 追加 `property_count/properties`，仅在 `abi_version >= 3` 时读取，避免越界读取 v2 插件结构体；`PinMetadata` 不再出现 `kProp`，新增 `PropertyMetadata`。同时修掉 `StringProcessTool` 三张表尺寸比较误用 `&&`（应为 `||`）与输入引脚空判缺失。冒烟测试新增 14 项断言（属性往返、v1 迁移、版本容忍、属性元数据拷贝与上限/空指针拒绝），`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 16 组（键生命周期与插件闭环）：`PinKey` 由 `std::string_view` 改为 `std::string`，字典键由 map 节点自行持有，删除 `Tool::owned_keys_` 这个手工保活补丁；引脚/属性常量改为 `inline static const PinKey`（`constexpr std::string` 可移植性不佳）。新增 `Tool::hasProperty()`，`Tool` 的移动构造改为 `= delete`（引脚/属性回指 owner，移动会留下悬垂指针）。新增 `source/agile_vision/sample_tool/` 示例插件：导出 `GetToolClsID/CreateToolInstance/DestroyToolInstance/GetToolABIVersion/GetToolMeta` 五个 C 符号与 v3 静态元数据，产物后缀 `.agvt`，Debug 为 `_d`。冒烟测试新增 `TestPluginLoadEndToEnd` 12 项断言，首次端到端覆盖"LoadLibrary → 符号解析 → ABI 协商 → 元数据拷贝 → 建实例 → 属性读写 → 运行 → 卸载后实例仍可用"，验证了删除器持有 loader 的设计。`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 17 组（属性控制权回归子类）：`PropertyDesc` 增加 `default_value`，`declareProperty` 提供 `int/float/String` 默认值重载并在声明时写入，新增 `resetProperty()` 恢复默认；`PropertyValue` 作为校验/通知的值视图。新增两个**回调式**扩展点 `setPropertyValidator` / `setPropertyChangedHandler`（刻意不用虚函数：任何新虚函数都会改变 Tool vtable，破坏既有插件），所有 `setProperty*`、`resizeProperty` 走"校验 → 写入 → 通知"。新增 `propertyBytes/setPropertyBytes`，为复杂状态提供 `kBytes` 不透明逃生口，框架只负责存取、不解释内容（因此不需要新增帧段与 ABI 版本）。`PropertyMetadata` 增加 `default_text`（C ABI 未扩展，插件静态元数据中为空，已在文档标注）。示例插件改用声明期默认值并演示非负校验。冒烟测试新增 22 项断言（默认值/重置/元数据默认文本、拒绝写入不改值且不通知、接受写入通知一次、bytes 属性往返与越界拒绝、插件校验拒绝负值），`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 18 组（ABI v4：默认值进入插件元数据）：`kToolAbiCurrent` 升到 4，`ToolMetaC` 末尾追加 `const char* const* property_defaults`（与 `properties` 等长，可为空）。**刻意不扩展 `PropertyMetaC`**：结构体数组的步长一旦变化，按 v3 编译的插件元数据会被越界读取；并列数组没有这个问题。`CopyToolMetadata` 仅在 `abi_version >= 4` 且指针非空时读取，逐项写入 `PropertyMetadata.default_text`；v3 及更早结构的同一字段被忽略。示例插件补上 `{"7"}` 默认值数组。冒烟测试新增 5 项断言（v4 拷贝默认值、v3 忽略该字段、缺省为空、插件默认值可达、v3 版本仍受支持），总计 171 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 19 组（Pin 语义清理：方向与持久化解耦）：`PinType{kInput,kOutput,kProp}` 改名为 `PinDirection{kIn,kOut}`——属性早已不是引脚，枚举里不该再有一个"属性"值；`PinMetadata::pin_type` 更名 `direction`，C ABI 字段 `PinMetaC::pin_type` 名字保留、数值仍为 0/1，`CopyToolMetadata` 对 0/1 之外的值（如旧版 kProp=2）直接拒绝。帧内判别值与方向解耦，新增 `detail::kPinRecord{Input,Output,LegacyProperty}` 常量：2 只用于读取 v1 旧帧。拓扑帧升级 v3：**引脚记录彻底移除载荷槽**（v1/v2 的载荷字段按帧版本决定是否读取），因为引脚数据是管道里的瞬时值、落盘没有意义；属性值仍由 `PRPS` 段持久化（配置需要还原）。`ReadFrameHeader` 新增可选版本回传参数。用例调整：用"手工构造 v2 帧"替换原先"改版本字节"的伪兼容测试（v3 起版本决定记录布局，改字节不再等价于旧帧），并新增"非方向 pin_type 被拒"。`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 20 组（持久化抽离：`TopologyCodec`）：新增 `core/topology_codec.h/.cpp`，把 `Solution/Procedure/Process/Tool` 里的帧读写整体搬出：`Write(const T&)` / `Read(buffer, size, T&, ToolFactory*)` 成为通用入口，编解码器作为四个领域类的 friend 直接读私有结构；领域对象只保留一行转发的兼容门面。编码器只接收 `PinDesc` 与 `PropertyDesc`，**拿不到 `SourcePin::dataBuffer()`**，"引脚数据不落盘"从约定升级为结构约束。`detail` 的帧格式/版本/段逻辑不再出现在领域对象实现里；后端替换（如 protobuf）只需另写一个编解码器。新增用例 3 项（编解码器直接往返、引脚与属性恢复、门面输出与编解码器逐字节一致），总计 174 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 21 组（类布局 ABI 与死代码清理）：新增 `kToolLayoutVersion` 常量与必须导出的 `GetToolLayoutVersion()`——`kToolAbi` 只约束元数据格式，管不了 `Tool` 的 vtable/成员布局，此前按旧 SDK 编译的插件会在第一次虚函数调用时崩溃；现在 `loadToolFile` 对布局版本做**精确匹配**，缺失或不一致在加载期拒绝并提示按当前 SDK 重编。新增反例夹具 `agv_sample_tool_legacy`（同一份源码裁掉该导出），用例验证拒绝路径。同时清理：删除 `solution.cpp` 里已无调用方的 `DefaultCreator<Procedure*>` 特化与三处 `serialize_policy.h` include，并在该头文件标注「当前无调用方、仅作后端切换预留」。新增用例 4 项（插件布局版本匹配、未知工具为 0、无布局版本的插件被拒），总计 177 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 22 组（执行模型：engine 注入、并行走池、自等拦截）：`Engine::syncRunProcess` 现在把 `engine` 注入过程上下文，修复"同步子过程内的工具再提交异步任务必失败"的断链；`RunThreadTask` 开跑前把 `work_id` 写回过程上下文并记录执行线程 id。新增 `Engine::runBatch(tasks)`：有 engine 时并行层改用线程池（受并发上限约束），无 engine 时保留 `std::async` 回退；在池线程内调用会退化为顺序执行以避免饥饿。`cancel(wait=true)` 命中"目标工作是当前线程执行的"时跳过阻塞等待并记告警，消除自等死锁。`ThreadPool` 新增 `tryEnqueue`（返回是否接受）与 `isWorkerThread`；`commit` 在入队失败时回滚工作表返回 `kNullId`。顺带修复 `windows.h` 的 `min/max` 宏污染：`win_header.h` 定义 `NOMINMAX`，`IdSeed` 用括号化 `(max)()`。新增用例 7 项（同步注入、池内并行、自等取消不挂起等），`ctest` 增加 60s 超时把死锁回归转成失败，总计 185 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 23 组（默认执行入口改为计划驱动）：`Process::run()` 不再直接按配置顺序执行，而是先编译/复用**执行计划**再按稳定拓扑序串行执行。计划由稳定 Kahn 生成：有依赖严格拓扑、无依赖保持配置顺序；有环时编译失败、`run()` 返回 false 且不执行任何工具。计划在工具增删、`connect`、拓扑帧加载后失效（`invalidateExecutionPlan`），新增 `ensureExecutionPlan()` 供流程层提前校验；`runInTopologicalOrder()` 成为 `run()` 的别名，新增 `runInConfiguredOrder()` 作为旧语义逃生口，`runInParallelLayers()` 改为复用同一计划（不再每次重建依赖图）。新增用例 5 组（反序建图自动重排、无依赖保持配置序、有环默认拒绝且零执行、新连接使计划失效、逃生口忽略环），总计 201 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 24 组（执行作用域 ExecutionScope）：新增 `core/execution_scope.h/.cpp`，一次执行一个 `ExecutionScope{engine, root_work_id, abort, deadline}`；`Engine::commit` 创建工作级 scope 并存入 `Work`，`RunThreadTask` 调 `Process::run(scope)`。`Process` 用 `detail::ScopeGuard` 把 scope 绑定到线程（并发入口为每个池任务各自绑定），工具不改签名、通过 `CurrentExecutionScope()/CurrentEngine()/CurrentScopeCancelled()` 读取（实现在 core DLL 内，跨模块共享同一 thread-local）。`syncRunProcess` 检测到当前线程已在 scope 内时复用父 scope，子过程因此继承取消令牌与截止时间；`cancel()` 改为置共享 `AbortToken`。`RunContext` 删除 5 个从未读写的字段，仅保留兼容字段。新增用例 5 组（取消/超时 scope 拒绝执行、工具内可见 engine、同步子过程继承 scope、cancel 经令牌到达运行中工具），总计 216 项断言；`tools/style_check.py` 零违规。

- 第 25 组（判环并入计划 + 取消级联）：新增 `Process::validateExecutionPlanRecursive()`，递归编译本过程及全部子过程的执行计划；`Procedure::run()` 改用它替代原先"临时构造 RelationshipNetwork 再判环"，根计划因此被缓存复用，只建一次图。`AbortToken` 增加父链（`setParent`）：在某个 scope 内 `commit` 的异步子工作把令牌挂到父令牌上，父取消沿链生效、子取消不影响父；`WorkResult::cancelled` 同时反映直接与级联取消。新增用例 2 组（Procedure 遇到环不提交且零执行、异步子过程继承父取消链并提供 `AsyncSpawnTool` 夹具），总计 223 项断言；两个基于 sleep 的取消用例改为等待工具的 `started` 标志，消除启动时机竞态；CTest 超时放宽到 120s。Release/Debug 双配置构建与测试通过。

- 第 26 组（Tool 布局 ABI v2：显式 ExecutionScope）：`Tool::requestOutputData()` 改为 `requestOutputData(ExecutionScope& scope)`，执行作用域从 thread-local 过渡态升级为接口显式参数；`Tool::run()` 保留为兼容入口（无外部 scope 时自建），新增 `Tool::run(ExecutionScope&)`，`Process` 与并行任务都显式传同一 scope。`kToolLayoutVersion` 由 1 升到 2，旧插件按设计被宿主拒绝加载、需按新 SDK 重编；`sample_tool`、`stdtool` 两个工具与冒烟测试的 5 个夹具同步改签名。Status 语义扩展为 0=成功、1=Pin 兼容失败、2=作用域取消/超时跳过、3=`requestOutputData` 失败。新增断言：工具收到的显式 scope 与 thread-local 指向同一对象。`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 27 组（控制流工具：Break / Loop / Condition）：新增 `LoopControl`（`execution_scope.h`，每轮一份、嵌套隔离）与 `CurrentLoopControl()`；实现 `BreakTool`（不在循环内返回 false）、`LoopProcessTool`（`WhileCondition` 可选输入、`IterationIndex` 输出、`MaxIterations` 属性、每轮继承父 scope 并换新循环控制）、`ConditionProcessTool`（`Condition` 必选输入，子过程 1=Then / 2=Else，Else 缺省视为跳过）。三个工具构造时都调用 `autoCreateProcesManager()`（补齐此前缺失导致的空指针）。同时清理：删除长期无调用方的 `core/serialize_policy.h` 与 CMake 的 `AGV_SERIALIZER_BACKEND` 开关，序列化后端固定为内嵌 proxy。新增用例 5 组（按次数循环、Break 提前跳出、嵌套循环只跳内层、循环外 Break 失败、条件选分支），总计 237 项断言；`tools/style_check.py` 零违规，Release/Debug 双配置构建与测试通过。

- 第 28 组（彻底移除 RunContext 与 thread-local）：`RunContext`/thread-local 访问器（`CurrentEngine`、`CurrentScopeCancelled`、`CurrentLoopControl`、`ScopeGuard`）全部删除，执行作用域只走显式参数。`Engine::commit` 增加可选父 `ExecutionScope` 参数用于取消级联；`syncRunProcess(p, scope)` 复用父 scope；`Procedure::run(Engine&, bool)` 返回 `WkId`；`Solution` 用 `work_ids_` 记录每个流程的工作号；`Process` 用 `lastWorkId()` 保存最近一次异步提交。`ProcessRunner` 全部改为收 `ExecutionScope&`，`WaitProcessTool` 通过 `lastWorkId()` 等待，`BreakTool` 直接读 `scope.loop`。新增用例调整 2 项（Runner 缺 engine、显式 scope 继承），总计 236 项断言；Release/Debug 双配置构建与测试通过。

- 第 29 组（Pin 布局一次性声明并封闭）：新增 `PinDecl{key, spec, alias, optional, deprecated}` 与 `Tool::declareSinkPins/declareSourcePins`（支持 `std::span` 与 `initializer_list` 重载），构造期整批校验（空 key、重复 key、与另一方向重名）后一次写入；`Tool::sealPinLayout()` 在 `ToolFactory` 创建实例后调用，`Tool::run/connect` 也会自动封闭，封闭后 `add*`/`declare*` 一律拒绝。`TopologyCodec::EnsurePin` 由"缺则补建"改为**严格校验**：帧里的端口必须已声明且 `DataSpec` 兼容，未声明即拒绝加载。`kToolLayoutVersion` 升到 3（新增布局状态成员）；stdtool 三个工具、sample_tool 与测试夹具改为声明式布局。新增用例 2 组（封闭后拒绝新增 Pin、含未声明端口的帧被拒绝），并调整反射/迁移断言。Release/Debug 双配置构建与测试通过。

- 第 30 组（SinkPin fallback：参数可写死也可被上游驱动）：`SinkPin` 新增可选 `DataBuffer fallback_` 与 `setDefaultValue/hasFallback/dataBuffer`——`dataBuffer()` 已绑定读上游 SourcePin、未绑定读 fallback；`PinDecl` 增加 `PropertyValue default_value`，`declareSinkPins` 声明时安装默认值。Property 保持纯配置不变，实现了"配置项既能写死也能被上游驱动"而不引入第二套连接。新增用例 2 组（fallback 读写、declare 默认值），总计 243 项断言；Release/Debug 双配置构建与测试通过。

- 第 31 组（source/sink 统一命名）：把方向味的 `InputPin/OutputPin` 改为职责味的 `SinkPin/SourcePin`，`ProduceInfo` 改为 `SourceRef`；连接与依赖图词汇从 produce/consume 收敛为 source/sink：`Tool::setPinConnection` → `connect`、`collectPinLinkages` → `collectLinks`、`consumers()` → `sinks()`、`ToolLinkage{producer, produce_pin_key, consumer, consume_pin_key}` → `{source, source_key, sink, sink_key}`、`getInputPin/getOutputPin/addInputPin/addOutputPin/declareInputPins/declareOutputPins` → `getSinkPin/getSourcePin/addSinkPin/addSourcePin/declareSinkPins/declareSourcePins`，对应文件 `input_pin → sink_pin`、`output_pin → source_pin`、`produce_info → source_ref`。纯改名不动布局/虚表，`kToolLayoutVersion` 保持 v4；旧插件因符号名变更需重编。Protobuf 契约 `pbInputPin/pbOutputPin/pbProduceInfo` 暂未同步改名（package 仍是占位、与 C++ 模型本就脱节）。Release/Debug 双配置构建与测试通过。

- 第 32 组（移除 SourceRef POD，改用 SourcePin* + PinKey）：删除 `source_ref.h`/`SourceRef`；`SinkPin` 直接持有 `SourcePin* source_` 与 `PinKey source_key_`，`bind(SourcePin*, const PinKey&)`、`source()/sourceKey()/dataBuffer()`；`Tool::connect(sink_key, SourcePin*)` 通过源引脚所属 Tool 反查 key（Pin 布局封闭后映射稳定），`collectLinks` 不再扫描源工具；`ToolLinkage`/`PinBinding`/`ArcData` 去掉从未被任何工具消费的 `data_location`。拓扑帧升到 **v4**：绑定表变为 `[sink_key][source_iid][source_key]`，读取端对 v1–v3 仍消费并丢弃尾部 `data_location`。未归属任何工具的源引脚会被 `connect` 拒绝（key 无法唯一确定）。SinkPin 成员变化使 `kToolLayoutVersion` 升到 5，旧插件需重编。Protobuf 契约 `pbProduceInfo.data_location` 暂未同步（package 仍是占位）。Release/Debug 双配置构建与测试通过。

- 第 33 组（子图从 Tool 移到 Process，删除 ProcessManager）：`Process` 直接拥有 `child_processes_` / `active_child_iid_` / `parent_process_`，新增 `appendChildProcess/removeChildProcess/clearChildProcesses/findChildProcess/getActiveChildProcess/setActiveChildIid/parentProcess`；`Tool` 删除 `child_process_manager_` 与 `getProcessManager/getMutableProcessManager/autoCreateProcesManager`，删除 `ProcessManager` 类。控制流工具改为按 iid 引用所在 Process 的子过程（Loop 的 `ProcessIID`、Condition 的 `ThenProcessIID/ElseProcessIID`、StringProcessTool 沿用 `ProcessIIDList`）。拓扑帧升到 v5：子过程段 `PCGM` 从工具帧移到进程帧；读取端对旧帧工具内的 PCGM 消费后丢弃（子图不再恢复）。`kToolLayoutVersion` 升到 6（Tool 成员变化）。树遍历 `findChildProcess/getRootProcess` 改为沿 `child_processes_` 下钻 / 沿 `parent_process_` 回溯。新增/调整用例：Loop/Condition 改为"宿主 Process + appendChildProcess + iid 属性"，子过程树往返与深度上限用例改为 Process 子图。Release/Debug 双配置构建与测试通过。

- 第 34 组（分支与异步触发工具）：新增 `BranchProcessTool`（`BranchSelector` 输入 + `BranchProcessIIDList` 属性，按索引选择所在 Process 的子图；多个表项可指向同一 iid，实现共享子图）与 `AsyncProcessTool`（`ProcessIID` 属性，经 `ProcessRunner::runAsync` 提交子过程、挂父取消令牌，不等待完成）；删除实现后遗留的空占位 `async_process.h/.cpp`，`sync_procedure_tool.*` 仍为占位。新增用例 12 项断言（分支 0/1、越界、共享 iid、异步提交与等待完成），总计 252 项；style 零违规，Release/Debug 双配置构建与测试通过。
- 第 35 组（工具组合所有权）：`Process::tools_` 改为 `std::vector<ToolUPtr>`（`ToolUPtr = std::unique_ptr<Tool, ToolDeleter>`）；`ToolDeleter` 默认 `delete`，插件实例携带 `DestroyToolInstance` 与 loader 的 `shared_ptr`，保证 DLL 卸载后实例仍可析构。新增 `MakeTool<T>` 构造辅助，`ToolFactory::createTool/CreatorFunc` 返回 `ToolUPtr`（Studio、示例与测试同步）。`Process::child_processes_` 经评审仍保留 `std::vector<std::shared_ptr<Process>>` 共享持有。拓扑帧与 `kToolLayoutVersion` 不变（Tool 布局未改）。Style 零违规，Debug 全量构建与 ctest 通过。
- 第 36 组（移除冗余中断标志）：删除 `Process::setInterrupt`、`interrupt_` 成员，以及 `runToolsLocked`/`runInParallelLayers` 中的中断检查与复位；`Engine::cancel` 只取消 Work 的共享 `AbortToken` 并置 `cancelled`。取消状态统一由 `ExecutionScope` 表达（第 24/28 组方向），不再有逐过程标志与 scope 双重判定。删除 `TestInterruptFlagAtomic`（取消路径已由 scope/令牌用例覆盖）。Style 零违规，Debug 构建与 ctest 通过。
- 第 37 组（移除冗余 active child）：删除 `Process::setActiveChildIid` / `activeChildIid` / `getActiveChildProcess`（前两者仅测试使用，后两者无任何调用方）与 `active_child_iid_` 成员；拓扑帧升到 **v6**，子过程段去掉从未被消费的 `[active_iid]` 字段，读取端对 v5 及更早帧消费后丢弃。新增 v5 兼容用例（手工构造带 active_iid 的子过程段）。Style 零违规，Debug 构建与 ctest 通过。

- 第 38 组（StringProxy 职责拆分与缺陷修复）：`StringProxy` 收回为纯字节流门面，只保留值语义与 `STRP` 帧编解码；数值解析、UTF-8/宽字符与 ACP 转换、ASCII 大小写、UID 生成下沉到新增的 `basic/str_util.h/.cpp` 自由函数（`ToString/ParseNumber/ToInt32/ToUInt32/ToInt64/ToUInt64/ToDouble/ToWide/ToUtf8/AcpToUtf8/Utf8ToAcp/ToLowerAscii/ToUpperAscii/NewUid`），删除全仓零调用的 19 个方法（`FromInt/FromUInt/FromLargeInt/FromLargeUInt/FromDouble/toInt/toUInt/toLargeInt/toLargeUInt/toDouble/toLower/toUpper/FromLocale/encodeFromLocale/decodeToLocale/FromWString/encodeFromWString/decodeToWString/NewUID`）。修复：①Win32 两段式转换的 `capacity+1` 使返回值尾部多 2 个 `\0`（`decodeToLocale("ab").size()` 曾为 4）；②`std::to_string(double)` 只有 6 位小数导致精度丢失（`FromDouble(1e-7).toDouble()` 曾为 0）；③`stringstream` 解析受全局 locale 影响且静默部分解析；④`isalpha(char)` 对 UTF-8 负字节是 UB；⑤`loadBytes` 在失败前已改写对象；⑥`std::wstring_convert` 已弃用且抛异常；⑦`NewUid` 的 Linux 分支依赖未链接的 libuuid、且两平台大小写不一致；⑧移动赋值缺 `noexcept`。新增 `operator==`/`operator<=>`/`std::hash`/`size/empty/view/clear/swap`/移动构造（`std::string&&`）；`AppendBytes` 改 `insert`、`serializeToBytes` 改单趟写入。冒烟测试新增 5 组用例覆盖上述修复。**ABI 提示**：删除的 19 个导出方法属破坏性变更，仓库外已编译且引用它们的插件需重新编译。

- 第 39 组（删除 StringProxy）：第 38 组把它裁成纯字节流门面后，全仓生产代码已无任何调用方——`vec_proxy` 只剩一条 `!same_as<E, StringProxy>` 排除约束，`text.h` 只剩一句注释，其余调用点都已改用 `WriteString/ReadString`。一个“为接口一致性而存在、却处处被特化绕开”的适配器已无价值，故整体删除 `basic/string_proxy.h/.cpp`。字符串帧保留：`detail::WriteString/ReadString`（`basic/portable_stream.h`）是唯一实现，魔数常量更名 `kStringProxyMagic` → `kStringMagic`（值仍为 `STRP`，**字节格式不变**）。`VecProxySerializableMember` 去掉排除约束；`element_proxy.hpp`/`dict_proxy.hpp`/`vec_proxy.hpp` 移除其 include。冒烟测试把 4 项帧用例改写为直接测 `ReadString`，删除只验证 `std::string` 转发的值语义用例。**ABI 提示**：类型整体消失，仓库外引用它的插件必须改造；同时消除了“导出类内含 `std::string`”的跨 DLL STL ABI 风险（第 38 组只做了文档提示）。

- 第 40 组（删除 Procedure，方案直接持有根过程）：`Solution` 改为 `vector<ProcessUPtr> process_list_`，API 由 `createProcedure/findProcedure/removeProcedure/numberOfProcedures` 改为 `createProcess/findProcess/removeProcess/numberOfProcesses`；`run()` 对每个根 Process 先 `validateExecutionPlanRecursive()` 判环，再 commit/sync；删除 `procedure.h/.cpp`、`core_typedef` 的 `ProcedurePtr/ConstProcedurePtr` 与 `active_run`，`Process` 新增 `checkDataflowCycle()`。拓扑帧升到 **v7**：方案帧直接是 `[process_count][Process 帧...]`，**不再兼容 v6 及更早方案帧**（产品未发布）；工具/过程帧的历史记录读取保持原样。Studio 的流程对象由 `Procedure*` 改为根 `Process*`（`processAt/currentProcess`），demo/smoke_test/proto/文档同步。Release/Debug 构建与测试通过。

- 第 41 组（Solution 运行模式）：新增 `RunMode{kSingle,kLoop}` 与 `RunOptions{mode, async_run, max_cycles, interval, stop_on_failure}`，`Solution::run(RunOptions)` 统一单次/循环入口；`kLoop` 为每个根过程启动后台循环线程（独立 AbortToken，父令牌用于 stop 中断当前轮），新增 `stop()/isRunning()`，`waitAll` 等待循环结束，`cancelAll` 先停循环再取消单次工作。新增用例 3 组（单次参数入口、循环 max_cycles、无限循环 stop），断言 347 → 359；Release/Debug 构建与测试通过。Studio 的 `FlowMeta.mode`（Continuous/Triggered/Single）尚未接线到该接口，可作为后续项。

- 第 42 组（统一异步执行）：删除 `Engine::syncRunProcess`（两个重载）、`Process` 的全部公共执行入口（`run`/`runInTopologicalOrder`/`runInConfiguredOrder`/`runInParallelLayers` 及 scope 重载）与 `Solution` 的同步模式（`run(bool)`、`RunOptions::async_run`）。`Process` 改为私有 `execute(scope, mode)`（friend `Engine`/`ProcessRunner`）；`Engine::commit` 增加 `ProcessRunMode` 参数（`kTopological`/`kConfiguredOrder`/`kParallelLayers`），工作线程按策略执行，子工作继承父 scope 的截止时间。`ProcessRunner::runSync` 改为 `runChildInline`（框架内部内联执行子过程，控制流工具使用），不再依赖引擎同步入口；Studio 试运行与 demo/测试改为调用方自行 `commit + wait`。断言 359 保持；Release/Debug 构建与测试通过。

- 第 43 组（删除 Solution，Engine 独立）：删除 `solution.h/.cpp` 与 `TopologyCodec` 的方案帧（`kSolutionFrameMagic`、`Write/Read(Solution)`）；工程直接是一棵根 `Process` 树，`Process::serializeToBytes/loadBytes` 编码整棵树。`Engine` 改为独立实例，新增 `LoopOptions` 与 `startLoop/stopLoop/isLooping/waitLoop` 承接原 `Solution` 的循环执行。Studio 改为持有根 `Process` + `Engine`（流程=子过程，文件=`Process` 帧），demo/测试改用 `Engine::commit + wait`；删除 `solution.proto`。旧方案帧文件不再可读（产品未发布）。Release/Debug 构建与测试通过。

- 第 44 组（Process 执行必须经 Engine）：`Process::execute` 入口校验 `scope.engine`，为空直接记录错误并返回 false；`ProcessRunMode::kParallelLayers` 删除 `std::async` 回退，统一走 `Engine::runBatch` 并检查返回值（入队失败该层记为失败）；`process_run_control::RunChildInline` 同样要求 `scope.engine` 非空。纯 `Tool::run` 预览仍可无引擎。toolbox 控制流用例补建 Engine，冒烟新增"空引擎内联执行被拒绝"断言。Release/Debug 构建与测试通过。

- 第 45 组（Process 结构编辑安全）：新增 `structure_mutex_` 与 `active_runs_`，工具增删（`appendTool/insertTool/removeTool`）、子过程增删（`appendChild/removeChild/clearChildren`）与 `loadBytes` 统一持锁串行，执行期间一律拒绝并返回 false；`Tool::connect` 同样拒绝；`serializeToBytes` 持结构锁做快照；新增 `isExecuting()`。顺带修复 `Engine` 结果登记与 promise 的顺序竞态（先 record+erase 再 set_value，避免 `wait()` 返回后 `getResult()` 查不到）。新增用例：执行中改结构被拒绝、4 线程并发 appendTool 串行化。Release/Debug 构建与测试通过。

- 第 46 组（Process 树与单引擎不变量）：`appendChild` 收紧为严格单父树——拒绝自引用、祖先环与已有父过程的子过程；`removeChild`/`clearChildren` 拒绝移除执行中的子过程；新增进程树级递归锁 `treeMutex()`，`children_`/`parent_` 修改、整树序列化/重载、`getRoot`/`findChild` 统一加锁，反序列化重载前解除旧子过程父指针。Engine 侧新增单引擎约束：Process 记录 `active_engine_`，`commit` 发现目标过程在其他引擎执行中返回 `kNullId`，`execute` 入口兜底拒绝；`lastWorkId` 改为按引擎区分（`lastWorkIdFor`）。新增用例：树约束、运行中子过程不可移除、跨引擎并发拒绝。Release/Debug 构建与测试通过。

- 第 47 组（配置写入门禁、线程池身份、结果句柄）：新增 `Tool::canModifyConfiguration()`，宿主过程执行期间拒绝 `connect`、属性/名称写入、校验与变更回调；`ThreadPool::isWorkerThread` 改为按池身份（`thread_local const ThreadPool*`）比较，修复跨池误判；`Engine::runBatch` 明确返回值语义（false 仅表示池停止后任务就地执行），Process 并行层不再因返回值把整层标记失败且就地执行补异常隔离；`Engine::completed_results_` 容量可配置（默认 4096），淘汰时记录告警；新增 `WorkHandle` 与 `commitWithResult`，用 `std::shared_future` 让调用方长期持有结果，不受结果表淘汰影响。新增用例：执行期属性写入被拒、结果表淘汰后句柄仍可取结果；`Engine(线程数, 结果表容量)` 支持测试注入。Release/Debug 构建与测试通过。

- 第 48 组（插件工厂线程安全、clsid 唯一与元数据一致性）：`ToolFactory` 公开接口加内部递归锁，`createTool/getToolMeta/getAllToolMetas` 等可跨线程查询创建；同一 clsid 只允许一个来源——加载插件时拒绝与已加载文件或其他进程内 creator 冲突，`registerCreator` 拒绝已由插件加载的 clsid。`loadToolFile` 在元数据协商后构造探针实例，校验静态 `ToolMetaC` 与实例声明（`pinMetadata()`/`propertyMetadata()`/`getClsGuid()`）逐项一致，不一致拒绝加载；同步修正内置 Status 引脚别名为 `Status`、condition 插件补充 Status 元数据、sample_tool Out 别名与运行时一致。新增用例：clsid 冲突双向拒绝、4 线程并发 createTool。Release/Debug 构建与测试通过。

- 第 49 组（P2 清理与整树快照）：`ProcessRunMode` 移到 `core_typedef.h`，`engine.h` 不再包含 `process.h`；`Process::structure_mutex_` 改为递归锁，`TopologyCodec::WriteProcess/ReadProcess` 逐层锁住过程结构、`Tool::connect` 持宿主结构锁，使整树序列化/重载与结构编辑、Pin 连接互斥（树级锁 + 过程结构锁双锁）；删除无调用的 `Process::runTools`/`Process::checkDataflowCycle` 与 `package` 空壳 `bytes_writer`/`compressor`。Release/Debug 构建与测试通过。

- 第 50 组（序列化辅助统一）：`basic/portable_stream.h` 新增通用 `WriteFrameHeader/ReadFrameHeader`（版本区间、载荷上限参数化），`WriteFramedBytes/ReadFramedBytes` 与 `ByteWriter::beginFrame` 改为复用；`core/serialization_frame.h` 删除自带的 U8/U32 读写实现，改用 `using agv::detail::WriteU8/ReadU8/WriteU32/ReadU32`，`WriteBytes` 使用 `agv::detail::AppendBytes`，`WriteFrameHeader/ReadFrameHeader` 委托通用实现（保留拓扑帧版本范围与 kMaxFrameBytes 上限）。拓扑/Proxy 线格式不变，全部往返用例通过。Release/Debug 构建与测试通过。

## 11.6 演进优先级建议

1. **高**：接入 Protobuf 后端并补全 package 模块。
2. **中**：补齐 agv_toolbox 占位工具（`SyncProcedureTool`）。P1 三项与 P2 的拓扑序列化、插件 ABI 元数据、子过程树帧、底层字节流端序/魔数约束均已落地。
3. **低**：收敛 `_AUTO_FUNC_TRACK_` 调试宏；`DirectedGraph::existArc` 对 key 类型 `empty()` 的依赖改为模板约束；为绘制图元与并发路径补充更多单元测试；对外分发前确认内嵌源码授权条款。
