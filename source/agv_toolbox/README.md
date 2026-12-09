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
│   └── agv_tool_gui_interface.h         # 共享 GUI 接口 ToolGuiPlugin 与统一 IID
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

## 当前状态

- 8 个工具的 logic/gui 子工程骨架已就位（StringProcessTool / WaitProcessTool / SyncProcedureTool /
  LoopProcessTool / BreakTool / ConditionProcessTool / BranchProcessTool / AsyncProcessTool）。
- 逻辑实现与界面均为**占位**（`getClsGuid` + 空 `requestOutputData` / 空面板），
  `stdtool` 原模块保持不变，待后续逐个迁入实现。
- 构建开关：根 `CMakeLists.txt` 的 `AGV_BUILD_TOOLBOX`（默认 ON）；GUI 插件在缺 Qt6::Widgets 时自动跳过。

## tool.json（GUI 插件元数据）

每个 GUI 插件通过 `Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")` 内嵌 `tool.json`，
由宿主用 `QPluginLoader::metaData()["MetaData"]` 读取，字段：

| 字段 | 含义 |
| --- | --- |
| `clsid` | 对应逻辑工具 clsid（与 .agvt 的 GetToolClsID 一致） |
| `displayName` | 工具箱显示名 |
| `category` | 工具箱分组 |
| `typeKey` | 画布类型标识 |
| `prefix` | 节点命名前缀 |
| `description` | 说明 |
| `logicFile` | 逻辑插件目标名（加载 `<logicFile>_d.agvt` / `<logicFile>.agvt`） |

## 图像源工具（ImageSourceTool）

`tools/image_source/` 是首个完整示例：逻辑插件用 Qt6::Gui 的 QImage 解码本地图像文件夹，
输出 4 个引脚（`Image` 图像数据、`TotalCount` 总个数、`CurrentFileName` 当前文件名、`CurrentIndex` 当前序号）；
属性 `Folder` / `Format` 配置目录与格式；GUI 插件面板可直接选择目录。
