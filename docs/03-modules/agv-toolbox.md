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
│   └── tool_property_panel.h         # 共享 QWidget 属性面板（纯视图，只消费字段快照）
├── viewmodel/
│   ├── core_tool_view_model.h        # 领域适配实现：core::Tool → ToolViewModel
│   ├── core_source_pin_adapter.h     # ViewModel 适配器：core 工具/流程 → UI 数据源树快照与引用解析
│   └── tool_property_adapter.h       # ViewModel 适配器：Tool 属性 → 属性面板字段快照
├── i18n/                             # 每个工具插件独立中文翻译 <tool>_zh_CN.ts
└── tools/<tool>/
    ├── logic/   # <tool>_contract.h / <tool>_export.h / <tool>.h/.cpp / plugin_entry.cpp
    └── gui/     # <tool>_panel.h/.cpp / gui_plugin.cpp
```

## 已迁移工具（12 个）

| 工具 | clsid | 命名空间 `agv::toolbox::<tool>` |
| --- | --- | --- |
| StringBranchTool | `6A571A8E-4C5B-4500-A5E7-6CB506DB1BDF` | `string_branch` |
| WaitExecTool | `70eec671-9f3c-4b15-ad7a-c38b44c4c7da` | `wait_exec` |
| SyncExecTool | `sync-exec-tool` | `sync_exec` |
| LoopProcessTool | `loop-process-tool` | `loop_process` |
| BreakLoop | `break-loop` | `break_loop` |
| ConditionCheckTool | `condition-check-tool` | `condition_check` |
| ConditionBranchTool | `condition-branch-tool` | `condition_branch` |
| AsyncExecTool | `async-exec-tool` | `async_exec` |
| StringOperatorTool | `F0F4A7C7-1F01-4B1E-A2BC-5E5A61114C46` | `string_operator` |
| LogicOperatorTool | `logic-operator-tool` | `logic_operator` |
| MakeTextTool | `make-text-tool` | `make_text` |
| ImageSourceTool | `image-source-tool` | `image_source`（依赖 Qt6::Gui） |

## 关键约定

- **契约头 `<tool>_contract.h` 是唯一跨子工程边界**：逻辑插件与 GUI 插件都 include 它，但它不含 Qt 头、不链接逻辑 DLL。clsid 与原 stdtool 版本一致，保证序列化兼容。
- 产物：逻辑插件 `agv_toolbox_<tool>[_d].agvt`，GUI 插件 `agv_toolbox_<tool>_gui[_d].dll`，统一输出到 `bin/<Config>`。
- 每个子工程的 `CMakeLists.txt` 只写一行（调用公共模板），新增工具照抄目录即可。
- 翻译：源码英文源文 + `tr()`/`qsTr()`，中文译文按工具插件独立成文件（`i18n/<tool>_zh_CN.ts`，共享基类 `ToolPropertyPanel` 单独一份 `i18n/tool_property_panel_zh_CN.ts`），由 `agv_studio` 汇总编译为 `.qm` 并在启动时逐一加载。

## 构建

由根 `CMakeLists.txt` 的 `AGV_BUILD_TOOLBOX`（默认 ON）控制；逻辑插件无条件构建，GUI 插件在缺 Qt6::Widgets 时自动跳过。公共模板见 `cmake/agv_toolbox_{logic,gui}_plugin.cmake`。

## 与旧 stdtool 的关系

原 `agile_vision.stdtool` 模块已删除，10 个工具全部迁入本工程并逐个经 `ToolFactory` 端到端验证（见 `toolbox_test.cpp` 的 `TestToolbox*EndToEnd` 用例）。`SyncExecTool` 已实现：属性 `ProcessIID` 指定直接子过程，`requestOutputData` 通过 `process_run_control::RunChildInline` 在当前线程同步执行该子过程；引擎为空、子过程不存在或子过程失败均返回 false。

## tool.json 与插件管理器

每个 GUI 插件用 `Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")` 内嵌元数据；
宿主（`agv_studio` 的 `ToolboxRegistry`）扫描插件目录，读取 `QPluginLoader::metaData()["MetaData"]`，
按 `logicFile` 用 `ToolFactory::loadToolFile` 加载对应逻辑插件，从而让工具箱条目完全由插件提供。

`displayName`、`category`、`description` 可写为 locale→文本的本地化对象（如 `{"en": "...", "zh_CN": "..."}`），
宿主按当前语言选择文本（精确 locale → 语言主码 → `en` → 首个值），旧的纯字符串写法兼容。
`AgvToolPluginManager::setLanguage(locale)` 会刷新插件信息与 `toVariantList()` 的对应字段。

`ToolGuiPlugin::createPanel(ToolViewModel* view_model, QWidget* parent)` /
`ToolQmlPanel::createQuickPanel(ToolViewModel* view_model, QQuickItem* parent)` 是插件工厂边界（View 层）：
宿主 `StudioDocument` 先用 `viewmodel/core_tool_view_model.h` 的 `CoreToolViewModel` 把 `core::Tool*`
包装为纯 Qt 的 `ToolViewModel`（`interfaces/tool_view_model.h`），再连同所有权交给 GUI 插件；
插件用 `view_model` 构造面板控制器（`*_panel_controller.*`，只依赖 `ToolViewModel`）并绑定到 QML 面板
或 QWidget 兜底面板（例如 ImageSourceTool 的 `ImageSourcePanelController` 暴露 `folder`/`format` 属性，
QWidget 面板只订阅 `folderChanged`/`formatChanged` 并回写属性）。GUI 插件、面板控制器、QML 与 `interfaces/`
均不包含 `agile_vision/core`，GUI 插件也不链接 `agile_vision.core`；`ToolViewModel` 所有权随调用转移，
返回 nullptr 时由插件或管理器释放。

### 图像源工具（ImageSourceTool）

首个完整示例：逻辑插件用 Qt6::Gui 的 QImage 解码本地图像文件夹，输出 4 个引脚
（`Image` / `TotalCount` / `CurrentFileName` / `CurrentIndex`），属性 `Folder` / `Format` 配置目录与格式。
`agv_studio --toolbox-selftest` 覆盖：插件发现 → 创建工具 → 读文件夹 → 校验 4 个输出。

### 逻辑运算工具（LogicOperator）

按 VM「逻辑」算子语义实现逻辑判定：属性 `Operation`（`AND`/`OR`/`NOT`/`NAND`/`NOR`）与 `DataCount`（`NOT` 固定 1 行，其余 2–6 行）；
每行通过 `DataN`(Bool) 或 `ValueN`(Int，非 0 为真) 可选输入引脚订阅上游输出，输出 `Result`(Bool)、`ResultString`(String `OK`/`NG`)、
`ModuleStatus`(Int `1=OK/0=NG`)。行数与运算类型不符、存在未订阅行时执行失败且不写旧结果。
GUI 面板 `LogicOperatorToolPanel.qml` 提供运算类型五选一、数据行增删、共享 `AgvSourcePicker` 树状订阅（Bool 推荐 / Int 谨慎徽标）、运行结果三栏与底部执行栏；
`agv_toolbox_test` 的 `TestToolboxLogicOperatorEndToEnd` 覆盖元数据、各运算真值表、NOT 单行约束、拓扑帧往返与缺失订阅失败路径。
GUI 插件 `tool.json` 的 `typeKey` 为 `logic_operator`（`logic` 已是 Studio 内置模式类型键，不能复用）。

### 生成文本工具（MakeText）

按《CKVisionBuilder 软件使用手册》9.16「生成文本」（P158）实现：**不声明任何输入 `SinkPin`**（只有基类 `Status` 与
输出 `Text`(String) 两个输出引脚），数据行以三张等长动态数组属性 `RowIndexes`（编号 1..N）、`RowData`（数据链接
`"工具名.引脚名"`）、`RowFormats`（格式符 `%d` / `%f` / `%.Nf` / `%s`，长度 1..8）存储；`FormatText`（`%d` / `%f` / `%.2f` /
`%s` / `%%`）与 `WriteLog` 仍为标量属性，无 `DataCount` / `Format1..8`。`requestOutputData` 运行时才按 `RowData[i]`
解析同过程上游工具 `SourcePin`，读取其当前值并按 `RowFormats[i]` 转换写入 `Text`。行列表不一致、占位符数量不符、
链接为空/悬空或上游无数值时执行失败且不覆盖旧结果；`WriteLog=true` 时经 `AGV_LOG_INFO` 写日志。
GUI 面板 `MakeTextToolPanel.qml` 提供格式文本、数据列表（添加/删除/上移/下移、双击更改数据链接、格式下拉）、写日志与生成结果预览；
数据链接通过共享 `AgvSourcePicker` 树状选择（ViewModel 经 `viewmodel/core_source_pin_adapter.h` 的 `CaptureSourcePinTree` 投影，由 `agv_uikit/include/agv_uikit/source_pin_tree.h` 的 `BuildSourcePinTree` 构建，只列同流程其他工具的 SourcePin），
控制器维护三张行属性列表，绑定只写 `RowData` 并按上游类型写默认 `RowFormats`。
`agv_toolbox_test` 的 `TestToolboxMakeTextEndToEnd` 覆盖无 `SinkPin` 元数据、行属性列表默认值与校验、运行期引用解析与上游值刷新、
行格式独立生效、四类型格式化、精度与 `%%` 转义、空/悬空链接失败不覆盖旧结果与拓扑帧往返。

## 通用数据源选择器

工具面板涉及「选择上游工具输出」时统一复用（分层与交互约定见 [`docs/02-architecture/ui-mvvm-convention.md`](../02-architecture/ui-mvvm-convention.md)）：

- `source/agv_uikit/include/agv_uikit/source_pin_tree.h`（纯 UI 展示层，仅依赖 Qt）：定义
  `SourcePinTreeSnapshot` / `SourcePinItem` / `SourcePinToolItem` / `SourcePinValueType` / `SourcePinTypeFilter`；
  `BuildSourcePinTree(snapshot, filter)` 生成「流程 → 其他工具 → SourcePin」树
  （节点 `id/label/kind/key/type/value/children`），`SourcePinTypeFilter` 过滤 Bool/Int/Float/String，
  `ParseSourcePinReference()` 解析 `"工具名.引脚名"`；**不包含任何 `agile_vision/core` 头**。
- `source/agv_toolbox/viewmodel/core_source_pin_adapter.h`（ViewModel 适配层）：`CaptureSourcePinTree(self)` 把
  `agv::core::Tool` 所在流程的其他工具非 `Status` 输出引脚投影为快照（自动排除自身与输入引脚），
  `SourcePinValueText()` 读取当前值文本，`ResolveSourcePinReference(self, key, filter)` 解析引用并校验类型。
- `source/agv_uikit/qml/AgvSourcePicker.qml`（`AgvUiKit` 的 `AgvSourcePicker`）：树状弹层，支持搜索、
  展开/折叠、叶子回传 `key`、当前项高亮、可选 `badge`/`tone` 徽标与 `allowClear` 清除。
- 已接入：MakeText（四类标量）、LogicOperator（Bool/Int，带推荐/谨慎徽标）、StringOperator（仅 String）。
- QML 通用控件文案在 `source/agv_toolbox/i18n/agv_uikit_zh_CN.ts` 维护。
