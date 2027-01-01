# agv_toolbox：工具插件工程

把每个研发工具拆成**两个互相独立的子工程**，二者都走插件化加载，但技术栈刻意分离：

| 子工程 | 形态 | 加载机制 | 依赖 |
| --- | --- | --- | --- |
| `logic/` | 逻辑实现插件 | 复用框架 `ToolFactory` 的 C ABI（产物 `.agvt`） | `agile_vision.core` + `agv_build_config`，**不依赖 Qt** |
| `gui/` | 界面实现插件 | Qt `QPluginLoader`（`Q_DECLARE_INTERFACE` + `Q_PLUGIN_METADATA`） | `Qt6::Widgets` + 逻辑子工程的**契约头**（纯头文件，只 include 不链接） |

**依赖方向**：`gui/ → logic/ 的 *_contract.h 契约头`（单向，只认接口不认实现）。逻辑插件保持 Qt-free，
从而维持「框架核心不依赖 Qt」这一既有原则；GUI 插件是 Qt 的消费方。

## 目录结构

```text
source/agv_toolbox/
├── CMakeLists.txt                       # 聚合入口：公共模板 + 接口 + 各工具 logic/gui 子目录
├── README.md
├── cmake/
│   ├── agv_toolbox_logic_plugin.cmake   # 通用模板：逻辑插件（.agvt）
│   └── agv_toolbox_gui_plugin.cmake     # 通用模板：GUI 插件（Qt 插件）
├── interfaces/
│   ├── agv_tool_gui_interface.h         # 共享 GUI 接口 ToolGuiPlugin / ToolQmlPanel（只接收 ToolViewModel）
│   ├── tool_view_model.h                # 面板 ViewModel 抽象（纯 Qt）：属性/引脚/连接/执行，UI 访问工具的唯一入口
│   └── tool_property_panel.h            # 共享 QWidget 属性面板（纯视图，只消费字段快照；BindToolPropertyPanel 绑定 VM）
├── viewmodel/
│   ├── core_tool_view_model.h           # 领域适配实现：CoreToolViewModel 把 core::Tool 包装为 ToolViewModel
│   ├── core_source_pin_adapter.h        # ViewModel 适配器：core Tool/Process → UI 数据源树快照 / 引用解析
│   └── tool_property_adapter.h          # ViewModel 适配器：Tool 属性 → 属性面板字段快照
├── i18n/                                # 每个工具插件独立中文翻译 <tool>_zh_CN.ts
└── tools/
    └── <tool>/                          # 8 个工具，各含 logic/ 与 gui/ 两个子工程
        ├── logic/
        │   ├── <tool>_contract.h        # 接口定义（clsid / 显示名 / 引脚属性 key）——GUI 依赖它
        │   ├── <tool>_export.h          # 导出宏（C ABI 符号用）
        │   ├── <tool>.h / .cpp          # 逻辑实现（占位，尚未迁入）
        │   ├── plugin_entry.cpp         # C ABI 入口 + 静态 ToolMetaC
        │   └── CMakeLists.txt
        └── gui/
            ├── <tool>_panel.h / .cpp    # 配置面板 QWidget（占位）
            ├── gui_plugin.cpp           # ToolGuiPlugin 实现 + Q_PLUGIN_METADATA
            └── CMakeLists.txt
```

## 关键约定

- **契约头 `*_contract.h` 是唯一跨子工程边界**：逻辑插件与 GUI 插件都 include 它，但它不含任何
  Qt 头、不链接逻辑 DLL，因此 GUI 可以安全依赖。clsid 与 `stdtool` 版本保持一致，保证序列化兼容。
- 命名空间：每个工具独立 `agv::toolbox::<tool>`，互不污染；共享 GUI 接口在 `agv::toolbox`。
- 产物：逻辑插件 `agv_toolbox_<tool>[_d].agvt`，GUI 插件 `agv_toolbox_<tool>_gui[_d].dll`，
  统一输出到 `bin/<Config>`。
- 每个子工程的 `CMakeLists.txt` 只写一行（调用通用模板），新增工具时照抄目录即可。
- **MVVM 分层**：GUI 插件（`ToolGuiPlugin` / `ToolQmlPanel`）是 View 层工厂，只接收宿主注入的 `agv::toolbox::ToolViewModel*`，不接触 `agv::core`；面板控制器（`*_panel_controller.*`，QML 注入名 `toolController`）同样只依赖 `ToolViewModel`，把通用 VM 投影为工具专有属性与命令。`tools/*/gui/`、`interfaces/`、QML 禁止包含 `agile_vision/core` 且 GUI 插件不链接 `agile_vision.core`；宿主（Studio）用 `viewmodel/core_tool_view_model.h` 的 `CoreToolViewModel` 在边界处包装 `core::Tool`。完整约定见 [`docs/02-architecture/ui-mvvm-convention.md`](../../docs/02-architecture/ui-mvvm-convention.md)。
- **工具名称编辑**：每个工具属性面板顶部都提供工具名称编辑行（QWidget 通用面板由 `ToolPropertyPanel::bind`（`BindToolPropertyPanel`）统一渲染，QML 面板使用 AgvUiKit 共享 `AgvToolNameRow`），经 `ToolViewModel::setToolName()` 写回 `Tool::name`（UTF-8，支持中文）；空名、同流程重名或工具执行中拒绝并恢复原名。`CoreToolViewModel` 改名成功后通知宿主（`StudioDocument::setToolNameChangedHandler`），Studio 据此刷新画布节点标题与属性面板标题，且不重建当前面板。

## 共享 QML 控件样式（AgvUiKit 模块）

工具面板统一以 QML 作为界面平台。共享样式由 `source/agv_uikit/` 提供（URI `AgvUiKit`），
与 AGV Studio 主界面**共用同一份 Theme 单例与基础控件**，是设计系统的单一事实源。
通用模板 `cmake/agv_toolbox_gui_plugin.cmake` 已链接该模块，新增工具无需重复配置。

面板接入方式：

```qml
import AgvUiKit 1.0

AgvPanel {
    title: qsTr("My Tool")
    AgvFormRow {
        label: qsTr("Threshold")
        AgvTextField { anchors.fill: parent; placeholder: "0.80" }
    }
}
```

| 控件 | 用途 |
| --- | --- |
| `Theme`（单例） | 颜色/字号/间距/圆角令牌，`Theme.dark` 可整体切换明暗 |
| `AgvPanel` | 四角圆角面板外壳，42px 纯色标题栏 + 信号条，默认属性 `body` 放置内容 |
| `AgvFormRow` | 左标签右控件的表单行，默认属性 `field` 放置输入控件 |
| `AgvButton` / `AgvSegmented` | 按钮（default/primary/danger/running/ghost）与分段切换 |
| `AgvTextField` / `AgvComboBox` | 输入框与下拉框，统一 2px 描边与焦点反馈 |
| `AgvCheckBox` / `AgvRadioButton` / `AgvButtonGroup` | 复选、单选与互斥按钮组 |
| `AgvSwitch` / `AgvToggleButton` | 开关与保持激活态的切换按钮 |
| `AgvSlider` / `AgvSpinBox` | 仪器滑块与数字步进输入 |
| `AgvLabel` / `AgvIcon` / `AgvDivider` / `AgvScrollBar` | 文本、矢量图标、分隔线、细滚动条 |

`source/agv_uikit/qml/AgvControlsPreview.qml` 是控件总览，可直接用 Qt 的 `qml` 工具加载预览。
`tools/image_source/gui/ImageSourceToolPanel.qml` 是接入范例：面板只用共享控件，
硬编码 palette 与布局尺寸已全部移除。Studio 侧通过薄包装保留 `AppButton`、`StyledField` 等
既有类型名，实现同样来自 AgvUiKit，因此业务组件无需改动。

## 当前状态

- 8 个工具的 logic/gui 子工程骨架已就位（StringBranchTool / WaitExecTool / SyncExecTool /
  LoopProcessTool / BreakLoop / ConditionCheckTool / ConditionBranchTool / AsyncExecTool）。
- 逻辑实现与界面均为**占位**（`getClsGuid` + 空 `requestOutputData` / 空面板），
  `stdtool` 原模块保持不变，待后续逐个迁入实现。
- 构建开关：根 `CMakeLists.txt` 的 `AGV_BUILD_TOOLBOX`（默认 ON）；GUI 插件在缺 Qt6::Widgets 时自动跳过。

## 国际化（i18n）

源码保留英文源文（`tr()`/`qsTr()`）；中文译文按工具插件拆分到 `source/agv_toolbox/i18n/`，每个带面板的工具插件一份独立语言文件：

| 语言文件 | 归属 |
| --- | --- |
| `image_source_zh_CN.ts` | `tools/image_source/gui/ImageSourceToolPanel.qml` |
| `string_operator_zh_CN.ts` | `tools/string_operator/gui/StringOperatorToolPanel.qml` |
| `logic_operator_zh_CN.ts` | `tools/logic_operator/gui/LogicOperatorToolPanel.qml` |
| `make_text_zh_CN.ts` | `tools/make_text/gui/MakeTextToolPanel.qml` |
| `tool_property_panel_zh_CN.ts` | 共享基类 `interfaces/tool_property_panel.h`（各 QWidget 兜底面板的属性标签） |
| `agv_uikit_zh_CN.ts` | 共享数据源选择控件 `source/agv_uikit/qml/AgvSourcePicker.qml`（弹层标题、搜索栏、空态、清除动作） |

`agv_studio` 的 CMake 用 `file(GLOB ... i18n/*.ts)` 汇总编译为 `.qm` 并编入 `:/i18n` 资源，启动时按 `*_zh_CN.qm` 逐一加载。
新增带面板的工具时，在本目录补一份 `<tool>_zh_CN.ts` 即可自动纳入构建与加载。

## tool.json（GUI 插件元数据）

每个 GUI 插件通过 `Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")` 内嵌 `tool.json`，
由宿主用 `QPluginLoader::metaData()["MetaData"]` 读取，字段：

| 字段 | 含义 |
| --- | --- |
| `clsid` | 对应逻辑工具 clsid（与 .agvt 的 GetToolClsID 一致） |
| `displayName` | 工具箱显示名；本地化对象（locale→文本）或兼容的纯字符串 |
| `category` | 工具箱分组；本地化对象或纯字符串 |
| `typeKey` | 画布类型标识 |
| `icon` | 工具功能图标名（AgvUiKit `AgvIcon` 图标表名称，如 `cam` / `logic` / `branch`）；缺省按 `typeKey` 回退 |
| `prefix` | 节点命名前缀 |
| `description` | 说明；本地化对象或纯字符串 |
| `logicFile` | 逻辑插件目标名（加载 `<logicFile>_d.agvt` / `<logicFile>.agvt`） |

`displayName`、`category`、`description` 支持多语言：字段可写为 locale→文本对象（当前提供 `en` 与 `zh_CN`），
宿主按当前 locale 精确匹配，其次语言主码（如 `zh`），再回退 `en`，仍无匹配时取第一个可用值；旧的纯字符串写法继续支持。
例如：

```json
"displayName": { "en": "Condition Branch Tool", "zh_CN": "条件分支" },
"category": { "en": "Control", "zh_CN": "控制" },
"description": { "en": "Select one child process by branch index.", "zh_CN": "根据分支索引选择一个子过程。" }
```

`AgvToolPluginManager::setLanguage(locale)` 会刷新 `AgvToolPluginInfo` 及 `toVariantList()` 中对应字段，Studio 同时发出
`toolboxChanged`，使工具箱分组、显示名和说明按语言切换。

## 图像源工具（ImageSourceTool）

`tools/image_source/` 是首个完整示例：逻辑插件用 Qt6::Gui 的 QImage 解码本地图像文件夹，
输出 4 个引脚（`Image` 图像数据、`TotalCount` 总个数、`CurrentFileName` 当前文件名、`CurrentIndex` 当前序号）；
属性 `Folder` / `Format` 配置目录与格式；GUI 插件面板可直接选择目录。
其 QML 面板 `ImageSourceToolPanel.qml` 以 `AgvPanel + AgvFormRow + AgvTextField + AgvButton`
组合实现，是后续工具面板接入共享样式的参考模板。

## 字符串处理算子（StringOperatorTool）

`tools/string_operator/` 是继 `image_source` 之后的第二个**完整实现**示例，覆盖「输入来源二选一 + 六种规则 + 试运行」全部链路：

| 部件 | 说明 |
| --- | --- |
| 输入 | `InputString` 可选输入引脚（未绑定读手动输入属性）；属性 `UseUpstream` 切换「手动输入 / 上游绑定」 |
| 规则 | 属性 `Operation` 取 `trim` / `substring` / `split_pick` / `replace` / `concat` / `case_convert`，各规则参数各自独立成属性，由面板按规则显隐 |
| 输出 | `Result`(string) / `Success`(bool) / `ErrorMessage`(string)；**空串是合法结果，不得用空串判断失败** |
| 失败语义 | 规则失败只置 `Success=false` + `ErrorMessage`，`requestOutputData` 仍返回 true，下游流程可据此分支 |
| 配置校验 | 构造期用 `setPropertyValidator` 拒绝非法规则 ID、负数起始/长度、段号 <1、大小写目标非 0/1，属性保持原值 |
| 面板 | `gui/StringOperatorToolPanel.qml`（AgvUiKit）：输入来源 / 处理规则 / 试运行 / 输出字段四个分区；`StringOperatorPanelController` 直接调 `Tool::run()` 并回读输出引脚，不复制算法；任何配置改动都会让上一次结果失效（`hasRun=false`），避免旧的成功态被误读 |
| 绑定时序 | 面板的「来源」字段打开共享 `AgvSourcePicker` 数据源树（只列 STRING 类型的同流程其他工具 SourcePin），`bindUpstream` 经 `ResolveSourcePinReference` 解析引用后调用 `Tool::connect` 完成绑定——引脚直连仍是唯一真相源 |

与 `tools/string_branch/` 的区别：后者是**触发器**（按参考字符串匹配后同步/异步拉起子过程），二者语义不同、clsid 不同，互不替代。

## 逻辑运算算子（LogicOperator）

`tools/logic_operator/` 是第三个**完整实现**示例，按海康 VM「逻辑」算子语义与 `docs/design/agv-logic-preview.html` 样式实现：

| 部件 | 说明 |
| --- | --- |
| 运算类型 | 属性 `Operation` 取 `AND` / `OR` / `NOT` / `NAND` / `NOR`；`NOT` 固定 1 行数据，其余 2–6 行 |
| 运算数据 | 属性 `DataCount` 记录行数（默认 3）；每行对应一对可选输入引脚 `DataN`(Bool) 与 `ValueN`(Int，非 0 视为真)，由上游输出类型决定连接哪一族；行与行的增删移位由控制器维护引脚连接 |
| 输出 | `Result`(Bool 1/0)、`ResultString`(String "OK"/"NG")、`ModuleStatus`(Int 1=OK/0=NG)；基类 `Status` 仍为框架执行状态（0=OK），二者语义不同不可混用 |
| 失败语义 | 运算类型非法、行数与运算类型不符、存在未订阅或无数值的行时 `requestOutputData` 返回 false（`Status=kRequestOutputDataFailed`），不写旧结果 |
| 配置校验 | 构造期用 `setPropertyValidator` 拒绝非法运算类型与越界行数（1..6），属性保持原值 |
| 面板 | `gui/LogicOperatorToolPanel.qml`（AgvUiKit，VM 逻辑算子布局）+ `LogicOperatorPanelController`：只依赖 `ToolViewModel`；订阅数据用共享 `AgvSourcePicker` 树状选择（经 `ToolViewModel::captureSourceTree()` 取快照、由 `agv_uikit/source_pin_tree.h` 构建，只列同流程其他工具的 Bool/Int 输出，Bool 推荐 / Int 谨慎以徽标标注），`bindData` 通过 VM 解析 `工具名.引脚名` 并连接引脚；`runOnce` 经 VM 执行并回读输出引脚，任何配置变更都会让上一次结果失效 |

QML 面板契约见 `LogicOperatorToolPanel.qml` 文件头注释；候选清单不包含框架 `Status` 引脚（其 0=OK 约定与逻辑判定 1=OK 相反）。
`gui/tool.json` 的 `typeKey` 用 `logic_operator`（clsid `logic-operator-tool`），避免与 Studio 内置模式 `logic` 冲突导致添加工具时命中有误。

## 通用数据源选择器（AgvSourcePicker）

工具面板选择「上游工具输出」时统一复用同一套树状选择交互，不再各写候选浮层：

| 层 | 位置 | 说明 |
| --- | --- | --- |
| UI 展示模型（纯 Qt，不依赖 core） | `source/agv_uikit/include/agv_uikit/source_pin_tree.h` | 定义纯 UI 数据结构 `SourcePinValueType` / `SourcePinTypeFilter` / `SourcePinItem` / `SourcePinToolItem` / `SourcePinTreeSnapshot`；`BuildSourcePinTree(snapshot, filter)` 生成「流程 → 同流程其他工具 → 符合条件的输出引脚」三级树（QVariantList，节点字段 `id/label/kind/key/type/value/children`）；`ParseSourcePinReference()` 解析 `"工具名.引脚名"`；提供类型标签与过滤判定的纯函数 |
| ViewModel 适配器（允许依赖 core） | `source/agv_toolbox/viewmodel/core_source_pin_adapter.h` | `CaptureSourcePinTree(const core::Tool*)` 把同流程其他工具的非 `Status` 输出引脚投影为 `SourcePinTreeSnapshot`（排除自身与输入引脚）；`SourcePinValueText(const core::SourcePin*)` 读取当前值展示文本；`ResolveSourcePinReference(self, key, filter)` 解析引用并校验类型 |
| 视图层（QML 通用控件） | `source/agv_uikit/qml/AgvSourcePicker.qml`（模块 `AgvUiKit` 类型 `AgvSourcePicker`） | 树状弹层：搜索框（匹配标签/引用/类型/当前值并自动展开命中路径）、流程与工具节点点击展开/折叠、叶子 SourcePin 点击回传 `key` 并关闭、当前绑定项高亮、`badge`/`tone`（`brand` / `warning`）徽标、空态、可选 `allowClear` 清除链接；调用 `openFor(x, y, currentKey)` 打开；只消费树 schema，不接触领域对象 |
| 接入方式 | 控制器新增 `sourceTree` 属性与 `refreshSourceTree()` 槽：`agv::uikit::BuildSourcePinTree(view_model_->captureSourceTree(), filter)`（控制器只持 `ToolViewModel*`）；QML 放一个 `AgvSourcePicker { parent: root; tree: root.sourceTree; ... }`，在数据字段点击处调用 `openFor()` | MakeText（四类标量）、LogicOperator（Bool/Int + 推荐/谨慎徽标）、StringOperator（仅 String）已接入 |

接入要点：树节点只来自本工具 `hostProcess()` 所在流程的其他工具；只显示其他工具的非 `Status` 输出引脚；选中回调把节点 `key`（`"工具名.引脚名"`）交给工具自己的绑定逻辑（`Tool::connect` 或属性列表写入），通用控件不直接改工具状态。`source_pin_tree` 已从旧的 `interfaces/`（直接 include core）迁到 `agv_uikit`（纯 UI 展示模型）+ `viewmodel/`（core 适配器），解决 UI 控件与领域实现耦合的问题。

## 生成文本算子（MakeText）

`tools/make_text/` 按《CKVisionBuilder 软件使用手册》9.16「生成文本」（P158）实现，把多路上游数据组合成一个文本字符串：

| 部件 | 说明 |
| --- | --- |
| 格式文本 | 属性 `FormatText`：固定文本 + 格式占位符 `%d`（状态值/整数）、`%f` / `%.2f`（浮点数，支持 1–6 位精度）、`%s`（字符串）、`%%`（字面百分号）；占位符个数必须与数据行数一致 |
| 数据列表 | 三张等长动态数组属性 `RowIndexes`（编号 1..N）、`RowData`（数据链接 `"工具名.引脚名"`）、`RowFormats`（格式符 `%d` / `%f` / `%.Nf` / `%s`），长度 1..8；**不创建任何输入 `SinkPin`**，行数由列表长度派生，无 `DataCount` 与 `Format1..8` 属性 |
| 运行时解析 | `requestOutputData` 才按 `RowData[i]` 解析同过程上游工具的 `SourcePin`，按该引脚 `DataType` 读取当前值并以 `RowFormats[i]` 转换；行格式符是实际转换规则，`FormatText` 占位符只决定插入位置与个数 |
| 输出 | `Text`(String) 生成的文本字符串；基类 `Status` 仍为框架执行状态 |
| 写日志 | 属性 `WriteLog`（默认 false）：为 true 时经 `AGV_LOG_INFO` 将生成文本写入日志栏 |
| 失败语义 | 行属性列表长度不一致、占位符数量与行数不符、数据链接为空/悬空（工具或引脚不存在）、上游类型不支持或无数值时 `requestOutputData` 返回 false，不覆盖旧 `Text` |
| 配置校验 | `setPropertyValidator` 拒绝非法行编号（1..8）与非法行格式符，属性保持原值 |
| 面板 | `gui/MakeTextToolPanel.qml`（AgvUiKit，对齐 P158 交互：格式文本、数据列表的添加/删除/上移/下移、双击更改数据链接、格式下拉、写日志、确定/取消）+ `MakeTextPanelController`（只依赖 `ToolViewModel`）：数据链接用共享 `AgvSourcePicker` 树状选择（经 `ToolViewModel::captureSourceTree()` 取快照、由 `agv_uikit/source_pin_tree.h` 构建，列同流程其他工具的 Bool/Int/Float/String 输出），绑定时只写 `RowData` 并按上游类型写默认 `RowFormats`（不做引脚连接），`runOnce` 经 VM 执行并回读 `Text` |

QML 面板契约见 `MakeTextToolPanel.qml` 文件头注释；`gui/tool.json` 的 `typeKey` 为 `make_text`、`clsid` 为 `make-text-tool`。
`agv_toolbox_test` 的 `TestToolboxMakeTextEndToEnd` 覆盖无 `SinkPin` 元数据、三张行属性列表默认值与校验、运行期引用解析与上游值刷新、行格式独立生效、四类型格式化、精度与 `%%` 转义、空/悬空链接失败不覆盖旧结果、拓扑帧往返。
