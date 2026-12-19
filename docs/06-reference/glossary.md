# 术语表

## 领域概念

| 术语 | 英文 / 类 | 含义 |
| --- | --- | --- |
| 工程 | 根 `Process` | 一棵根 Process 树；子过程即流程/画布，Engine 由使用方独立持有 |
| 流程 | 根 `Process` | 一个可执行流程单元；iid/alias/run 均由根 Process 承担 |
| 过程 | `Process` | 基本执行单元，持有 Tool 列表，可嵌套子 Process |
| 工具 | `Tool` | 抽象算法单元，由插件 DLL 实现，持有 Pin 字典 |
| 引脚 / Pin | `SinkPin` / `SourcePin` | 工具的数据端口，两类互不继承，公共描述由 `PinDesc` 组合提供 |
| 属性 / Property | `ToolProperty` | 工具自身的配置值，由 Tool 声明，独立于引脚表，随 `PRPS` 段持久化 |
| 子过程 | `Process::children_` | Process 聚合引用的子图列表（`shared_ptr` 持有，严格单父树）；工具按 iid 引用，实现递归树 |
| 工作 ID | `wkid_t` | Engine 分配的异步任务标识，`kNullId=0` 为空值 |
| 执行作用域 | `ExecutionScope` | 一次执行的引擎、工作号、取消令牌、截止时间与循环控制；显式传参，不落盘 |
| 关系网络 | `RelationshipNetwork` | 基于有向图的工具依赖关系，支持判环 |
| 全局变量 | `GlobalVariable` | 基于 `std::any` 的类型安全全局变量容器 |

## 数据与序列化

| 术语 | 含义 |
| --- | --- |
| `DataSpec` | 引脚数据规格：主类型 + 子类型 + 数组长度（0=动态） |
| `DataBuffer` | 按 DataSpec 存储实际数据的缓冲，Pin 间共享 |
| `ImageHandle` | 组合 ImageData 与像素 owner 的自持有图像句柄；复制/移动共享所有权 |
| `ToolLinkage` | 高层连接三元组：source → sink + 各自 pin key |
| Proxy | graphics 模块的序列化代理（Vec/Dict/Combine/Element/ArrayX） |
| `Ref` 参数 | Proxy 模板的 bool 参数：false=拥有数据，true=引用宿主成员 |
| `loadBytes` | 反序列化接口，返回已消费字节数，失败返回 0 |
| pb 前缀 | Protobuf 消息命名前缀，如 `pbProcess`、`pbDataSpec` |

## 命名与缩写

| 术语 | 含义 |
| --- | --- |
| `agv` | AgileVision 根命名空间 |
| `agv::core` | 框架层命名空间 |
| `agv::toolbox::<tool>` | 每工具插件命名空间（逻辑与 GUI 共用，如 `agv::toolbox::string_process`） |
| `AGV_*_API` | 模块导出宏（如 `AGV_CORE_API`） |
| `AGV_*_EXPORT` | 导出侧编译开关，构建库时定义 |
| `AGV_*_API` | 模块导出宏统一前缀（如 `AGV_CORE_API`、`AGV_SYSTEM_API`） |
| `PLATFORM_WIN/LINUX/UNKNOWN` | 平台宏，定义于 `cross_platform.h` |
| 尾下划线 `_` | 类成员命名约定（`iid_`、`name_`） |
| `k` 前缀 | 常量与 `enum class` 成员命名约定（`kNullId`、`kInt`） |
| `_d` 后缀 | Debug 产物后缀（`agile_vision.core_d.dll`） |
| `.agvt` | 工具插件 DLL 文件的约定扩展名 |
| CLSID / GUID | 工具类标识，供 `ToolFactory` 按 ID 创建实例 |

## 构建术语

| 术语 | 含义 |
| --- | --- |
| preset | CMake 预设，`CMakePresets.json`（通用）/ `CMakeUserPresets.json`（本机） |
| 多配置生成器 | Visual Studio / Xcode，一次 configure 支持 Debug/Release 等多配置 |
| `$<CONFIG>` | CMake 生成器表达式，求值为当前配置名 |
| INTERFACE 目标 | `agv_build_config`，只传播编译要求不产出二进制 |
| vcpkg triplet | `x64-windows`，本机依赖目标平台 |
| `X_VCPKG_APPLOCAL_DEPS_INSTALL` | vcpkg 选项，安装时自动拷贝运行时 DLL |
| `AGV_BUILD_TESTS` | 顶层选项，控制是否构建 test 演示程序 |
| `AGV_REQUIRE_PROTOBUF` | 顶层选项，控制 Protobuf 缺失时是否配置失败 |
