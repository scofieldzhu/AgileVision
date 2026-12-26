# agv-toolbox 模块（工具插件工程）

位于 `source/agv_toolbox/`，把每个研发工具拆成**两个独立子工程**：

| 子工程 | 形态 | 加载机制 | 依赖 |
| --- | --- | --- | --- |
| `logic/` | 逻辑实现插件 | 复用 `ToolFactory` 的 C ABI（产物 `.agvt`） | `agile_vision.core` + `agv_build_config`，**不依赖 Qt** |
| `gui/` | 界面实现插件 | Qt `QPluginLoader`（`Q_DECLARE_INTERFACE` + `Q_PLUGIN_METADATA`） | `Qt6::Widgets` + logic 子工程的契约头（纯头文件） |

**依赖方向**：`gui/ → logic/ 的 <tool>_contract.h 契约头`（单向，只认接口不认实现）。逻辑插件保持 Qt-free，从而维持「框架核心不依赖 Qt」这一既有原则。

## 目录结构

```text
source/agv_toolbox/
├── CMakeLists.txt                    # 聚合入口：公共模板 + 接口 + 各工具 logic/gui 子目录
├── README.md
├── cmake/
│   ├── agv_toolbox_logic_plugin.cmake   # 逻辑插件通用模板（.agvt）
│   └── agv_toolbox_gui_plugin.cmake     # GUI 插件通用模板（Qt 插件）
├── interfaces/
│   ├── agv_tool_gui_interface.h      # 共享 GUI 接口 ToolGuiPlugin 与统一 IID
│   └── tool_property_panel.h         # 共享 QWidget 属性面板基类
├── i18n/                             # 每个工具插件独立中文翻译 <tool>_zh_CN.ts
└── tools/<tool>/
    ├── logic/   # <tool>_contract.h / <tool>_export.h / <tool>.h/.cpp / plugin_entry.cpp
    └── gui/     # <tool>_panel.h/.cpp / gui_plugin.cpp
```

## 已迁移工具（11 个）

| 工具 | clsid | 命名空间 `agv::toolbox::<tool>` |
| --- | --- | --- |
| StringProcessTool | `6A571A8E-4C5B-4500-A5E7-6CB506DB1BDF` | `string_process` |
| WaitProcessTool | `70eec671-9f3c-4b15-ad7a-c38b44c4c7da` | `wait_process` |
| SyncProcedureTool | `sync-procedure-tool` | `sync_procedure` |
| LoopProcessTool | `loop-process-tool` | `loop_process` |
| BreakTool | `break-tool` | `break_tool` |
| ConditionCheckTool | `condition-check-tool` | `condition_check` |
| ConditionBranchTool | `condition-branch-tool` | `condition_branch` |
| AsyncProcessTool | `async-process-tool` | `async_process` |
| StringOperatorTool | `F0F4A7C7-1F01-4B1E-A2BC-5E5A61114C46` | `string_operator` |
| LogicOperatorTool | `logic-operator-tool` | `logic_operator` |
| ImageSourceTool | `image-source-tool` | `image_source`（依赖 Qt6::Gui） |

## 关键约定

- **契约头 `<tool>_contract.h` 是唯一跨子工程边界**：逻辑插件与 GUI 插件都 include 它，但它不含 Qt 头、不链接逻辑 DLL。clsid 与原 stdtool 版本一致，保证序列化兼容。
- 产物：逻辑插件 `agv_toolbox_<tool>[_d].agvt`，GUI 插件 `agv_toolbox_<tool>_gui[_d].dll`，统一输出到 `bin/<Config>`。
- 每个子工程的 `CMakeLists.txt` 只写一行（调用公共模板），新增工具照抄目录即可。
- 翻译：源码英文源文 + `tr()`/`qsTr()`，中文译文按工具插件独立成文件（`i18n/<tool>_zh_CN.ts`，共享基类 `ToolPropertyPanel` 单独一份 `i18n/tool_property_panel_zh_CN.ts`），由 `agv_studio` 汇总编译为 `.qm` 并在启动时逐一加载。

## 构建

由根 `CMakeLists.txt` 的 `AGV_BUILD_TOOLBOX`（默认 ON）控制；逻辑插件无条件构建，GUI 插件在缺 Qt6::Widgets 时自动跳过。公共模板见 `cmake/agv_toolbox_{logic,gui}_plugin.cmake`。

## 与旧 stdtool 的关系

原 `agile_vision.stdtool` 模块已删除，10 个工具全部迁入本工程并逐个经 `ToolFactory` 端到端验证（见 `toolbox_test.cpp` 的 `TestToolbox*EndToEnd` 用例）。`SyncProcedureTool` 已实现：属性 `ProcessIID` 指定直接子过程，`requestOutputData` 通过 `process_run_control::RunChildInline` 在当前线程同步执行该子过程；引擎为空、子过程不存在或子过程失败均返回 false。

## tool.json 与插件管理器

每个 GUI 插件用 `Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")` 内嵌元数据；
宿主（`agv_studio` 的 `ToolboxRegistry`）扫描插件目录，读取 `QPluginLoader::metaData()["MetaData"]`，
按 `logicFile` 用 `ToolFactory::loadToolFile` 加载对应逻辑插件，从而让工具箱条目完全由插件提供。

`displayName`、`category`、`description` 可写为 locale→文本的本地化对象（如 `{"en": "...", "zh_CN": "..."}`），
宿主按当前语言选择文本（精确 locale → 语言主码 → `en` → 首个值），旧的纯字符串写法兼容。
`AgvToolPluginManager::setLanguage(locale)` 会刷新插件信息与 `toVariantList()` 的对应字段。

`ToolGuiPlugin::createPanel(agv::core::Tool* tool, QWidget* parent)` 把逻辑工具实例交给界面插件，
面板可直接读写 Tool 的属性（如 ImageSourceTool 的 Folder/Format）。

### 图像源工具（ImageSourceTool）

首个完整示例：逻辑插件用 Qt6::Gui 的 QImage 解码本地图像文件夹，输出 4 个引脚
（`Image` / `TotalCount` / `CurrentFileName` / `CurrentIndex`），属性 `Folder` / `Format` 配置目录与格式。
`agv_studio --toolbox-selftest` 覆盖：插件发现 → 创建工具 → 读文件夹 → 校验 4 个输出。

### 逻辑运算工具（LogicOperator）

按 VM「逻辑」算子语义实现逻辑判定：属性 `Operation`（`AND`/`OR`/`NOT`/`NAND`/`NOR`）与 `DataCount`（`NOT` 固定 1 行，其余 2–6 行）；
每行通过 `DataN`(Bool) 或 `ValueN`(Int，非 0 为真) 可选输入引脚订阅上游输出，输出 `Result`(Bool)、`ResultString`(String `OK`/`NG`)、
`ModuleStatus`(Int `1=OK/0=NG`)。行数与运算类型不符、存在未订阅行时执行失败且不写旧结果。
GUI 面板 `LogicOperatorToolPanel.qml` 提供运算类型五选一、数据行增删/订阅浮层（Bool 推荐 / Int 谨慎）、运行结果三栏与底部执行栏；
`agv_toolbox_test` 的 `TestToolboxLogicOperatorEndToEnd` 覆盖元数据、各运算真值表、NOT 单行约束、拓扑帧往返与缺失订阅失败路径。
GUI 插件 `tool.json` 的 `typeKey` 为 `logic_operator`（`logic` 已是 Studio 内置模式类型键，不能复用）。
