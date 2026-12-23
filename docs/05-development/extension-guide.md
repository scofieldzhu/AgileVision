# 扩展指南

## 10.1 新增一个标准工具

以 `agv_toolbox` 中已迁移的 `StringProcessTool` / `WaitProcessTool` 为范例。

1. **创建子工程**：在 `source/agv_toolbox/tools/<tool>/` 下建 `logic/` 与 `gui/` 两个子工程。`logic/` 写契约头 `<tool>_contract.h`（clsid / 显示名 / 引脚属性 key，GUI 依赖它）、导出头 `<tool>_export.h`、工具类 `<tool>.h/.cpp` 与 `plugin_entry.cpp`，命名空间 `agv::toolbox::<tool>`。
2. **继承基类**：`class XxxTool : public agv::core::Tool`（插件内类型不导出；C ABI 符号用 `<tool>_export.h` 的 `AGV_<TOOL>_TOOL_API`）。
3. **实现纯虚函数**：
   - `std::string getClsGuid() const override` — 返回唯一 GUID（用于 `ToolFactory::createTool` 的 clsid）。
   - `bool requestOutputData(agv::core::ExecutionScope& scope) override` — 实现算法，经 SinkPin 读上游数据、写 SourcePin；`scope` 携带本次执行的引擎、取消令牌与截止时间，长耗时算法应轮询 `scope.isCancelled()`。
4. **构造函数中一次性声明端口**：输入用 `declareSinkPins({{key, spec, alias, optional}})`，输出用 `declareSourcePins({{key, spec, alias}})`；配置值用 `declareProperty(key, spec, alias)` 声明（属性不是引脚），可直接带默认值（`declareProperty(key, spec, alias, 7)`）；控制流工具按 iid 引用所在 Process 的子过程（如 Loop 的 `ProcessIID`、Condition 的 `ThenProcessIID/ElseProcessIID`），子过程用 `Process::appendChild` 挂到宿主进程。
   需要"参数既可写死又可被上游驱动"时，把它声明为**带 fallback 的 optional 输入**：`PinDecl` 的 `default_value` 字段填 `PropertyValue`，未绑定时经 `getSinkPin(key)->dataBuffer()` 读默认值，已绑定时读上游；Property 仍只做纯配置。
   端口布局是**工具类型的固有属性**：声明在构造期完成，`ToolFactory` 创建后立即 `sealPinLayout()`（直接运行/连接时也会自动封闭），之后不允许再增删；外部只能 `connect`。需要按配置决定端口数量的工具，在构造函数里生成 `std::vector<PinDecl>` 后一次性声明。
   - 需要约束取值或写入后重算时，用 `setPropertyValidator` / `setPropertyChangedHandler` 安装回调（返回 false 的写入被拒绝，属性保持原值）。
   - 复杂结构（ROI、枚举组、矩阵）不必拆成多个属性：声明一个 `DataSpec::SingleBytes()` 属性，用 `setPropertyBytes/propertyBytes` 存自己的编码，框架只做持久化与反射。
   - `SAMPLE: ConstantIntTool 用默认值 + 非负校验演示了这套用法。`
5. **注册到 DLL**（插件形态）：在工具 DLL 中导出三个基础 C 符号供 `ToolFactory` 解析：
   - `GetToolClsID()` — 返回类 GUID 字符串
   - `CreateToolInstance(iid)` — `new XxxTool(iid)`
   - `DestroyToolInstance(tool*)` — `delete`

   元数据与布局符号为必需导出（PinMetaC 在 v5 移除 deprecated；v6 移除 subtype 并增加 PropertyMetaC.editor_hint，旧 v1–v5 元数据布局不再加载）：
   - `GetToolLayoutVersion()`（**必须**）— 返回 `agv::core::kToolLayoutVersion`。Tool 的 vtable/成员布局以及宿主 Process/Engine 布局无法跨版本兼容，宿主对布局版本做**精确匹配**；缺失或不一致直接拒绝加载（按旧 SDK 编译的插件必须重编；当前为 v12）。
   - `GetToolABIVersion()`（**必须**）— 返回 `agv::core::kToolAbiCurrent`（当前 6）
   - `GetToolMeta()`（可选）— 返回静态 `ToolMetaC`：`pins`/`PinMetaC` 描述输入输出端口，`properties`/`PropertyMetaC`（v3 新增）描述属性，`property_defaults`（v4 新增）是与 `properties` 等长的默认值文本数组（可为空指针）。宿主会立即拷贝，因此缓冲可复用；字段取值见 `core/tool_metadata.h`，`pin_count` 与 `property_count` 上限各 256。默认值用并列数组而非扩展 `PropertyMetaC`，是为了不改变该数组步长、保住 v3 布局；宿主只接受当前 v5 元数据布局。

    宿主 `loadToolFile` 会构造一个探针实例：若插件导出了静态元数据，就与实例实际声明（`pinMetadata()`/`propertyMetadata()`/`getClsGuid()`）逐项比对，不一致直接拒绝加载；若**未导出 `GetToolMeta` 或返回空指针**，则以探针实例的构造期声明为唯一元数据来源并缓存（后续 `getToolMeta()` 不需再次构造）。因此新插件可只在构造函数声明一次，无需维护两份 pins/properties；仍提供静态元数据时则必须与构造函数中的 `declare*Pins`/`declareProperty` 完全一致（含 alias、optional、属性 spec），内置 `Status` 输出也必须按 key/alias = `"Status"` 列出。

   进程内工具不导出 C 符号时，可用 `ToolFactory::registerCreator()` + `registerMetadata()` 接入，或直接由 `getToolMeta()` 反射实例。同一 clsid 只能有一个来源：已由插件加载的 clsid 再 `registerCreator` 会被拒绝，反之已注册 creator 的 clsid 加载插件文件也会被拒绝；`ToolFactory` 的公开接口内部加锁，可在多线程中查询/创建。
   - 插件导出函数由宿主在边界处做空指针检查与异常隔离：`GetToolClsID` 返回空/空串、插件调用抛出异常、creator 返回与所需 clsid 不一致的工具都会被拒绝；`ToolDeleter` 对插件销毁函数同样捕获异常。插件实现不应依赖异常跨 DLL 传播。
6. **接入构建**：`logic/CMakeLists.txt` 一行调用 `agv_toolbox_add_logic_plugin(<target> <EXPORT>)`（产物 `<target>[_d].agvt`，由 `ToolFactory::loadToolFile` 加载）；`gui/CMakeLists.txt` 一行调用 `agv_toolbox_add_gui_plugin(<target>)`（Qt 插件）；顶层 `agv_toolbox/CMakeLists.txt` 已按 `tools/<tool>/{logic,gui}` 目录 `add_subdirectory`。

要点：Tool 基类构造时自动添加 `Status` SourcePin，`run(scope)` 会先做作用域检查与 Pin 兼容校验再调 `requestOutputData(scope)`，无需在派生类重复这些逻辑。

### 10.1.1 参考实现：可加载插件（sample_tool）

`source/agile_vision/sample_tool/` 是一个**可直接构建、加载、卸载**的最小插件，建议以此为起点复制改造：

| 文件 | 作用 |
| --- | --- |
| `sample_tool_export.h` | 插件导出宏 `AGV_SAMPLE_TOOL_API`（与其他模块同构，非 Windows 为空定义） |
| `constant_int_tool.h/.cpp` | 示例工具：声明 `Value` 整型属性与 `Out` 输出引脚，`requestOutputData(scope)` 把属性写到输出 |
| `plugin_entry.cpp` | 导出 5 个 C 符号 + 静态 `ToolMetaC`（含 `PropertyMetaC` 属性数组） |
| `CMakeLists.txt` | 后缀改为 `.agvt`、Debug 加 `_d`、仅 `AGV_BUILD_TESTS` 下构建（测试夹具，不安装） |

- 产物：`build/<preset>/bin/<Config>/agv_sample_tool[_d].agvt`。
- 端到端用例 `TestPluginLoadEndToEnd` 覆盖：加载 → ABI 协商 → 元数据拷贝 → 建实例 → 属性读写 → 运行产出 → **卸载 DLL 后实例仍可用**（`ToolDeleter` 持有 loader 的 `shared_ptr`）。
- 起步步骤：复制目录改名 → 换 `kClsId` 与 `getClsGuid()` → 改引脚/属性 → 可选择删除 `GetToolMeta` 与静态数组（由探针反射）或**同步 `plugin_entry.cpp` 的静态元数据**（提供时宿主按 clsid 与 ABI 校验，不一致会拒绝加载）。
- 运行期注意：插件 DLL 依赖 `agile_vision.core.dll` 等宿主模块，Windows 按"exe 所在目录 → 系统目录 → PATH"解析，插件目录需在搜索路径内（或与宿主同目录）。

## 10.2 新增一个框架模块

1. 在 `source/agile_vision/` 下新建模块目录，添加 `CMakeLists.txt`。
2. 使用 `agv_add_module(agile_vision.<module>)`（如需额外源文件用 ARGN 传入），按依赖链接已有模块。
3. 定义 `<module>_export.h`，宏名 `AGV_<MODULE>_API`，开关 `AGV_<MODULE>_EXPORT`，Windows 下依据 `AGV_<MODULE>_EXPORT` 切换导出/导入。
4. 在根 `CMakeLists.txt` 的 `add_subdirectory` 序列中按依赖顺序加入（低层在前）。
5. 头文件 include 路径使用 `"agile_vision/<module>/..."`，与安装布局一致。
6. 命名空间按层归属：公共类型放 `agv` 根，业务类放 `agv::<module>`。

## 10.3 接入新的序列化后端

当前序列化后端固定为内嵌 proxy，不提供后端切换开关；Protobuf 契约在 `package/` 中仅作规划。若要接入 Protobuf：

1. 在 `package/CMakeLists.txt` 增加 `protobuf_generate()`，把 5 个 `.proto` 纳入目标并链接 protobuf 运行时；将 `AGV_REQUIRE_PROTOBUF` 设为 ON 或按需强制。
2. 实现领域对象 ↔ pb 消息的双向转换层（Process/Tool/Pin/DataBuffer），建议以 `TopologyCodec` 为边界，新增一个 pb 编解码器而不是改动领域对象。
3. 如果需要运行期切换后端，再引入新的构建选项与转发层；不要恢复已删除的空头文件式 `SerializePolicy`。
4. 注意 Tool 实例由 `ToolFactory` 按 clsid 创建，反序列化时先建实例再回填属性；Pin 连接关系用 `pbProduceInfo`/`pbInputPin`/`pbOutputPin` 的字段恢复。

## 10.4 扩展数据流连接

若需调整 Pin 连接机制：

1. 连接入口是 `Tool::connect(sink_key, SourcePin*)`（传 nullptr 断开），绑定与 SourcePin 侧 `sinks_` 登记由 SinkPin 内部维护，外部不要手工 attach/detach。连接前会校验两端 `DataSpec` 兼容，不兼容直接返回 false，且保留原有绑定。
2. 类型校验在 `Tool::checkPinDataCompatible()`，依赖 `DataSpec::compatibleWith()`：`data_type` 必须相等，`arry_size` 相等或任一方为动态（0）即可兼容。
3. 若启用 `RelationshipNetwork` 图联动，需在连接建立/断开时同步 `makeRelationship/breakRelationship`，并用 `checkCycle()` 防止数据流成环。
4. 图网络与 Pin 连接已联动：`RelationshipNetwork::buildFrom()` 在流程执行前从 Pin 连接即时派生依赖图，图仅作只读校验/调度分析，Pin 直连仍是唯一运行时真相源，不要维护第二份连接状态。

## 10.5 代码规范与验证

- 编写前阅读 [编码规范](coding-standard.md) 与 [CODING_STANDARD.md](../../CODING_STANDARD.md)。
- 提交前跑 `python tools/style_check.py`，确认零违规（用法见 [质量工具链](quality-toolchain.md)）。
- 编译验证：configure → Debug/Release build → install，确认无 error/无警告。
- 提交信息一律使用中文（项目约定）。

## 10.6 常见陷阱

| 陷阱 | 说明 |
| --- | --- |
| 头文件写 `using namespace` | 规范禁止，会被检查器拦截；改用显式限定 |
| PinKey 命名空间误判 | `PinKey` 在 `agv::core`（`core/core_typedef.h`），不在 `agv` 根 |
| 导出宏与命名空间错配 | 类在 `agv::core` 但公共类型在 `agv` 根；特化需放在模板所在空间 |
| 直接调用 spdlog | 应使用 `AGV_LOG_*` 宏（级别配置例外） |
| 多配置用 `CMAKE_BUILD_TYPE` | 应使用 `$<CONFIG>` 生成器表达式 |
| vcpkg spdlog 与 `SPDLOG_USE_STD_FORMAT` 混用 | 会导致 LNK2001，vcpkg spdlog 用 fmt 后端，勿手定义该宏 |
