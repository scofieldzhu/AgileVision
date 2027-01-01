# UI MVVM 架构与交互约定（AgileStudio / AgvToolbox）

本文是 AgileVision 所有桌面界面的**界面开发交互惯例**：AgileStudio（`source/agv_studio`）、
AgvToolbox 工具 GUI 插件（`source/agv_toolbox/tools/*/gui`）以及共享 UI 设计系统 AgvUiKit
（`source/agv_uikit`）均按本约定组织代码。

核心原则：**视图只认识 Qt 数据类型与 ViewModel 暴露的纯 Qt 属性/命令；领域对象（`agv::core`）
只在 ViewModel 与适配器层出现。UI 控件和展示工具不得依赖具体逻辑实现类。**

---

## 1. 分层与依赖规则

| 层 | 位置 / 代表 | 职责 | 允许依赖 | 禁止 |
| --- | --- | --- | --- | --- |
| View 视图层 | `source/agv_studio/qml/*.qml`、`source/agv_toolbox/tools/*/gui/*.qml`、`source/agv_uikit/qml/*.qml` | 声明式布局、样式、控件交互；展示 ViewModel 数据并发出用户命令 | Qt Quick / Qt Widgets、`AgvUiKit`、ViewModel 的 `Q_PROPERTY` / `Q_INVOKABLE` / 信号 | 包含 `agile_vision/core` 或引用 `agv::core` 类型；直接操作领域对象；在 QML 中保存业务算法或第二份真相 |
| UI 展示工具层 | `source/agv_uikit/`（QML 控件 + `include/agv_uikit/*.h`） | 跨 Studio / Toolbox 复用的控件与无状态展示模型（树快照、过滤、类型标签、引用文本解析等） | 仅 Qt（`Qt6::Quick` / `Qt6::QuickControls2` / `Qt6::Core` 等） | 依赖 `agile_vision.core`、`agv::toolbox` 或任何领域/工具实现类型；持有领域指针 |
| ViewModel 视图模型层 | Studio：`studio_controller.*`（QML 注入 `studio`）；Toolbox：`<tool>_panel_controller.*`（QML 注入 `toolController`，只依赖 `ToolViewModel`，纯 Qt） | 把状态投影为 QML 可绑定的纯 Qt 数据；接收界面命令并校验、经 `ToolViewModel` 写回；管理刷新通知 | Qt、`interfaces/tool_view_model.h`、`viewmodel/` 适配器、`agv_uikit` 展示工具；Studio 根控制器可直接依赖 `agile_vision.core` | 把 `agv::core` 指针/容器暴露给 QML；业务逻辑散落到 QML；直接拼装静态界面（宿主面板装载服务除外） |
| Adapter 适配器层 | `source/agv_toolbox/viewmodel/core_tool_view_model.h`、`core_source_pin_adapter.h`、`tool_property_adapter.h` | 领域对象与 ViewModel/UI 模型之间的映射与命令转译（`core::Tool` → `ToolViewModel`；`Tool` → `SourcePinTreeSnapshot` / 属性字段快照） | Qt、`agile_vision.core`、`agv_uikit` 展示模型、`interfaces/` | 承载业务算法；被 QML、`agv_uikit` 或 GUI 插件包含；直接创建控件 |
| Model 领域层 | `source/agile_vision/*`（`agile_vision.core` / `basic` / `graphics`） | 流程/工具/引脚模型、执行引擎、序列化 | 标准库、spdlog 等 | 依赖 Qt UI；感知 ViewModel |

依赖方向：

```text
View (QML) ──属性/信号/Q_INVOKABLE──> ViewModel (QObject)
   │                                     ├──> Adapter（core 对象 ↔ UI 快照）
   │                                     └──> Model (agv::core)
   └──使用 AgvUiKit 控件与纯 Qt 数据

AgvUiKit（纯 Qt 展示层） <──调用生成树快照── Adapter / ViewModel
```

- `agv_uikit`、所有 `.qml`、`agv_toolbox/interfaces/` 与 `agv_toolbox/tools/*/gui/` **禁止**出现
  `agile_vision/core`、`agv::core`；`tools/style_check.py` 的 `UI_CORE_COUPLING` 规则会机械校验。
- 工具 GUI 插件（`ToolGuiPlugin` / `ToolQmlPanel`，View 层工厂）**只接收宿主注入的
  `agv::toolbox::ToolViewModel*`**（定义在 `source/agv_toolbox/interfaces/tool_view_model.h`，纯 Qt 抽象）；
  插件及其面板控制器、QML、兜底 QWidget 面板一律不包含 core 头、也不链接 `agile_vision.core`。
  插件用 ViewModel 构造面板控制器（`*_panel_controller`，把 `ToolViewModel` 投影为工具专有属性/命令），
  再经 `createWithInitialProperties({{"toolController", ...}})` 注入 QML。
- 宿主在 ViewModel 边界完成领域 → ViewModel 的包装：`StudioDocument::createPluginQuickPanel/createPluginPanel`
  用 `view_model/core_tool_view_model.h` 的 `CoreToolViewModel` 把 `agv::core::Tool*` 包装为 `ToolViewModel`，
  再交给 `AgvToolPluginManager` 与 GUI 插件。**`ToolViewModel` 所有权随调用转移**：创建成功时挂在返回的
  面板/控制器对象树下，失败时由插件（或管理器无匹配时）负责释放。
- 工具实例名同样只经 `ToolViewModel::toolName()/setToolName()` 读写（UTF-8 可中文；空名、同流程重名或执行中
  拒绝并保持原名）。插件面板只调用该接口，改名成功后由宿主的名称变更回调同步画布与标题，插件不接触 core。
- QWidget 兜底面板同样遵守 View/ViewModel 分离：`ToolPropertyPanel` 只接收
  `ToolPropertyFieldView` 字段快照与写回回调；`BindToolPropertyPanel(panel, view_model)`（`interfaces/tool_property_panel.h`）
  通过 `ToolViewModel::propertyFields()/setPropertyField()` 完成读取与写回，面板与插件不包含任何 core 头。

---

## 2. 界面交互惯例（ViewModel ↔ View 契约）

### 2.1 属性与命令

- **只读数据**：`Q_PROPERTY(类型 name READ getter NOTIFY xxxChanged)`，`NOTIFY` 信号名与属性变化一一对应。
- **可写配置**：`Q_PROPERTY(... WRITE setter NOTIFY ...)`；setter 校验失败时保持原值并仍发出 changed 信号，
  让 QML 回读真实值，避免界面与模型脱节（例如 Tool 属性写失败）。
- **命令**：`Q_INVOKABLE` 或 `public slots`，命名用动词（`bindData` / `runOnce` / `refreshSourceTree`）；
  返回 bool 表示是否接受命令。
- **不得把 `agv::core` 类型放入 Q_PROPERTY**：所有列表/映射/树都必须投影为
  `QString` / `QStringList` / `QVariantList` / `QVariantMap` / `bool` / `int` 等纯 Qt 类型。
- **单一真相源**：QML 不缓存可写配置的副本；任何修改后以 ViewModel 属性为准重新绑定。
  ViewModel 也不复制领域算法（试运行直接调用 `Tool::run()` 并回读输出引脚）。

### 2.2 通用树/选择控件数据契约定

以 `AgvSourcePicker`（`AgvUiKit`）为例，树节点统一为纯 Qt 数据的嵌套结构：

| 字段 | 类型 | 含义 |
| --- | --- | --- |
| `id` | string | 唯一节点标识（`process` / `tool:<工具名>` / `pin:<工具名.引脚名>`） |
| `label` | string | 显示名 |
| `kind` | string | `process` / `tool` / `pin` |
| `key` | string | 仅引脚节点：上游引用 `"工具名.引脚名"` |
| `type` | string | 类型标签 `BOOL` / `INT` / `FLOAT` / `STRING` 等 |
| `value` | string | 当前值展示文本，空值用 `--` |
| `badge` / `tone` | string | 可选徽标文本与色调（`brand` / `warning`） |
| `children` | array | 子节点列表 |

- 控件只负责搜索、展开/折叠、回传 `picked(key)` / `cleared()`；不解析领域对象、不写工具状态。
- ViewModel 收到 `key` 后负责解析引用、校验类型并调用领域 API（`Tool::connect` 或写属性列表）。
- 打开选择弹层前由 QML 调用 ViewModel 的 `refreshSourceTree()`（或等价命令）拿到最新值；
  绑定/解绑/执行后 ViewModel 发出对应 changed 信号刷新树与行值。

### 2.3 命名与注入

- Studio 根 ViewModel：`StudioController`（`studio_controller.*`），QML 上下文属性名 `studio`。
- Toolbox 面板 ViewModel：`<Tool>PanelController`（`<tool>_panel_controller.*`），QML 注入属性名 `toolController`。
- 新增面板的 ViewModel 统一使用 `*ViewModel` 命名（或明确在类注释标明 ViewModel 角色）；
  适配器统一放 `source/agv_toolbox/viewmodel/*_adapter.h`；纯 UI 展示头统一放
  `source/agv_uikit/include/agv_uikit/*.h`。
- QML 头部文件注释写明 `toolController` / `studio` 的属性、命令契约；`previewMode` 示例数据必须与
  真实投影同构，便于纯界面预览。

### 2.4 线程、文本与布局

- ViewModel 在 UI 线程运行；读取可能被引擎线程写入的引脚值优先使用快照 API
  （如 `DataBuffer::snapshot()`），不要在 UI 线程长时间持锁裸读。
- 界面文案英文源文 + `tr()` / `qsTr()`；中文译文放 `source/agv_toolbox/i18n/<tool>_zh_CN.ts`
  或 `source/agv_studio/i18n/agv_studio_zh_CN.ts`；代码与注释中不得出现中文 UI 字符串。
- 静态控件、布局、尺寸优先在 `.qml` 声明；C++ 只做绑定、信号槽、动态内容与必要的兜底面板。
- 控件/配色/字号全部走 `AgvUiKit` 的 `Theme` 与基础控件，不硬编码 palette。

---

## 3. 案例：`source_pin_tree` 解耦

### 3.1 改造前的问题

旧实现 `source/agv_toolbox/interfaces/source_pin_tree.h` 是一个「UI 交互控件辅助头」，
却直接包含 `agile_vision/core/{data_buffer,process,source_pin,tool}.h`：

- `BuildSourcePinTree(const agv::core::Tool* self, ...)`：UI 层自己遍历 `Process::toolSnapshot()`、
  `Tool::pinMetadata()`、`SourcePin::dataBuffer()`；
- `ResolveSourcePinReference(const agv::core::Tool* self, ...)`：UI 层自己做领域查找与类型判断；
- `SourcePinValueText(const agv::core::SourcePin*)`：UI 层直接读领域数据缓冲。

结果是控件工具层与 `agv::core` 具体实现强耦合，且放在 `agv_toolbox/interfaces`，Studio 与未来
其他面板无法安全复用。

### 3.2 改造后的分层

| 文件 | 层 | 职责 | 是否依赖 core |
| --- | --- | --- | --- |
| `source/agv_uikit/include/agv_uikit/source_pin_tree.h` | UI 展示工具层 | `SourcePinValueType` / `SourcePinTypeFilter` / `SourcePinItem` / `SourcePinToolItem` / `SourcePinTreeSnapshot` 纯数据结构；`SourcePinTypeLabel`、`IsSourceTypeAllowed`、`MakeSourcePinReference`、`ParseSourcePinReference`、`BuildSourcePinTree(snapshot, filter)` 纯函数 | 否（仅 Qt） |
| `source/agv_toolbox/viewmodel/core_source_pin_adapter.h` | ViewModel 适配器层 | `ToSourcePinValueType(core::DataType)`、`SourcePinValueText(core::SourcePin*)`、`CaptureSourcePinTree(core::Tool*)`、`ResolveSourcePinReference(core::Tool*, key, filter)` | 是 |
| 工具面板 ViewModel（`*_panel_controller.cpp`） | ViewModel 层 | 两步组装：`CaptureSourcePinTree(tool_)` 得到快照 → `agv::uikit::BuildSourcePinTree(snapshot, filter)` 得到 QML 树；绑定命令用适配器解析引用 | 是（ViewModel 本层职责） |
| `source/agv_uikit/qml/AgvSourcePicker.qml` | View 层 | 只消费树节点 schema 与 `picked`/`cleared` 信号 | 否 |

数据流：

```text
agv::core::Tool / Process / SourcePin
        │  CaptureSourcePinTree(tool)           （ViewModel 适配器：领域 → UI 快照）
        ▼
agv::uikit::SourcePinTreeSnapshot
        │  agv::uikit::BuildSourcePinTree(snapshot, filter)   （纯 UI 展示模型）
        ▼
QVariantList 树（AgvSourcePicker 节点 schema）
        │  picked(key)                          （View → ViewModel 命令）
        ▼
ResolveSourcePinReference(tool, key, filter)   （ViewModel 适配器：校验并返回领域引脚）
```

### 3.3 新面板接入示例

```cpp
// ViewModel 层：捕获快照 → 交给 UI 工具层构建树
const agv::uikit::SourcePinTreeSnapshot snapshot = agv::toolbox::CaptureSourcePinTree(tool_);
QVariantList tree = agv::uikit::BuildSourcePinTree(snapshot, filter);

// 绑定命令：字符串解析在 UI 层，领域解析在适配器层
QString owner_name;
QString pin_key;
if(!agv::uikit::ParseSourcePinReference(key, &owner_name, &pin_key)){
    return false;
}
const agv::core::SourcePin* source = agv::toolbox::ResolveSourcePinReference(tool_, key, filter);
```

QML 侧保持：

```qml
AgvSourcePicker {
    parent: root
    tree: root.sourceTree
    pickerTitle: qsTr("Select data source")
    allowClear: true
    onPicked: function(key) { root.toolController.bindData(root.activeRow, key) }
    onCleared: { root.toolController.bindData(root.activeRow, "") }
}
```

---

## 3.4 案例：`ToolGuiPlugin` 与 ViewModel 注入

旧接口 `ToolGuiPlugin::createPanel(agv::core::Tool*, ...)` / `ToolQmlPanel::createQuickPanel(agv::core::Tool*, ...)`
让界面插件（View 层工厂）直接接收领域对象，导致每个 GUI 插件都编译期依赖 `agile_vision/core`。

改造后的边界：

| 层 | 文件 | 职责 |
| --- | --- | --- |
| ViewModel 抽象（纯 Qt） | `source/agv_toolbox/interfaces/tool_view_model.h` | `ToolViewModel`：属性读写（`propertyValue` / `setPropertyValue` / `resizeProperty` / `propertyFields`）、引脚与连接（`captureSourceTree` / `resolveSourcePin` / `connectSource` / `disconnectSource` / `sinkSourceReference` / `sourcePinValue` / `sinkPinValue`）、执行（`run`）；`ToolSourcePinRef` 为纯 Qt 解析结果 |
| 领域适配实现 | `source/agv_toolbox/viewmodel/core_tool_view_model.h` | `CoreToolViewModel` 包装 `agv::core::Tool*`，内部复用 `CaptureSourcePinTree` / `ResolveSourcePinReference` / `CaptureToolPropertyFields`，是 toolbox UI 层唯一出现 `agv::core` 的位置 |
| 插件接口（View 工厂） | `source/agv_toolbox/interfaces/agv_tool_gui_interface.h` | `ToolGuiPlugin::createPanel(ToolViewModel*, QWidget*)`、`ToolQmlPanel::createQuickPanel(ToolViewModel*, QQuickItem*)`；只含 Qt 类型 |
| 面板 ViewModel（纯 Qt） | `tools/*/gui/*_panel_controller.*` | 构造函数接收 `ToolViewModel*` 并接管所有权；把通用 VM 投影为工具专有属性/命令，全部通过 VM 完成读写与试运行 |
| 宿主边界 | `source/agv_studio/studio_document.cpp`、`agv_tool_plugin_manager.*` | 创建 `CoreToolViewModel(tool)` 注入插件；管理器/插件按「传入即接管」规则释放 |

流程：

```text
StudioController（根 ViewModel）
   │  selectedToolPtr() → agv::core::Tool*
   ▼
StudioDocument::createPluginQuickPanel()
   │  new CoreToolViewModel(tool)          （领域 → ToolViewModel 包装）
   ▼
AgvToolPluginManager → ToolQmlPanel::createQuickPanel(view_model, parent)
   │  new XPanelController(view_model)     （面板 ViewModel 投影为 QML 属性/命令）
   ▼
QML 面板（toolController）
```

---

## 4. 新增界面/面板检查清单

- [ ] 新增/修改的 `.qml`、`source/agv_uikit/`、`agv_toolbox/interfaces/`、`agv_toolbox/tools/*/gui/`
      不包含 `agile_vision/core`、不引用 `agv::core`；`python tools/style_check.py source/agv_uikit` 与
      `python tools/style_check.py source/agv_toolbox` 中相关规则零违规。
- [ ] GUI 插件通过 `ToolViewModel*` 获取数据与执行命令，不在插件/控制器中保存 `agv::core` 指针。
- [ ] ViewModel 只向 QML 暴露纯 Qt 类型属性/命令；QML 不持有 `agv::core` 指针。
- [ ] 领域 → UI 的投影放在 `viewmodel/*_adapter.h` 或 ViewModel 私有实现中，不放进 `agv_uikit` 或 QML。
- [ ] 树/列表选择复用 `AgvUiKit` 控件与约定 schema；弹层打开前刷新快照，选中后由 ViewModel 执行绑定。
- [ ] 写操作校验失败时保持原值并通知界面回读；试运行直接调用真实逻辑并回读输出。
- [ ] 文案英文源文 + `tr()`/`qsTr()`；中文译文 .ts 已补齐；样式全部使用 `AgvUiKit` 令牌。
- [ ] 构建通过，`ctest` 通过，Studio `--selftest` / `--toolbox-selftest`（如涉及）通过。
