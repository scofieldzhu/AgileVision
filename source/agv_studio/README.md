# AGV Studio

基于 **Qt 6.8 / QML** 的流程编排工作台，界面按 [`docs/design/agv-studio-impact.html`](../../docs/design/agv-studio-impact.html)
1:1 还原；数据层直接使用 **AgileVision** 的领域对象（`Process（根过程即工程，子过程即流程）→ Tool`），
画布节点就是 Process 里的工具实例，连线就是 Pin 绑定，参数就是 Tool 属性；
流程/方案属性面板编辑的是根 Process 与方案级元数据，随工程一起保存。

![AGV Studio 深色主界面](docs/studio-dark.png)

## 构建与运行

前置条件：Qt 6.8.3（`msvc2022_64`）、VS2022 x64、vcpkg（`E:/Code/vcpkg`）。
CMakeUserPresets 已把 Qt 的 `CMAKE_PREFIX_PATH` 配好。

```powershell
cmake --preset vs2022-local
cmake --build --preset build-debug-local --target agv_studio

# 源码树运行：把 Qt 的 bin 放进 PATH，AGV 的 DLL 已在 exe 同目录
$env:PATH = "D:\Qt68\6.8.3\msvc2022_64\bin;$env:PATH"
.\build\vs2022-local\bin\Debug\agv_studio_d.exe
```

不需要构建 GUI 时，`-DAGV_BUILD_STUDIO=OFF` 可保持纯框架构建。

### 在 VS Code 中按 F5 启动

仓库已提供 `.vscode/` 配置，F5 会先按 CMake Presets 构建，再用 `cppvsdbg` 启动调试：

- `.vscode/tasks.json`
  - `AGV Studio: configure`：`cmake --preset vs2022-local`
  - `AGV Studio: build (Debug)`（默认构建任务）：`cmake --build --preset build-debug-local --target agv_studio`
  - `AGV Studio: build (Release)` / `AGV Studio: selftest (Debug)`
- `.vscode/launch.json`
  - `AGV Studio (Debug)`：启动 `build/vs2022-local/bin/Debug/agv_studio_d.exe`，
    `preLaunchTask` 自动构建，并把 Qt 的 `bin` 注入调试进程的 `PATH`
  - `AGV Studio (Release)` 与 `AGV Studio selftest (Debug)` 同理
- `.vscode/settings.json` 让 CMake Tools 固定使用 `vs2022-local` 预设

依赖扩展：C/C++（`ms-vscode.cpptools`）与 CMake Tools（`ms-vscode.cmake-tools`）。
`vs2022-local` 来自本机的 `CMakeUserPresets.json`（含 Qt/vcpkg 路径，已 gitignore）；
若 Qt 不在 `D:/Qt68/6.8.3/msvc2022_64`，同步修改 `tasks.json` 与 `launch.json` 中的 PATH。

### 安装为可分发目录

```powershell
cmake --install build/vs2022-local --config Release --prefix E:/Code/AgileVision/build/studio_dist
.\build\studio_dist\bin\agv_studio.exe
```

安装脚本通过 `qt_generate_deploy_qml_app_script` 一并部署 Qt 运行时、QML 插件与
`qt.conf`，vcpkg 依赖由 `X_VCPKG_APPLOCAL_DEPS_INSTALL` 自动拷贝，目标机器无需安装 Qt。

## 界面还原

设计稿 `docs/design/agv-studio-impact.html` 的最新版被拆成一组 QML 组件：

| 设计稿 | QML |
| --- | --- |
| CSS 颜色/字号/间距令牌 | `qml/Theme.qml`（单例，深/浅两套） |
| `.app` / `.app-bar` | `qml/Main.qml` / `qml/AppBar.qml` |
| `.panel` / `.panel-head` | `qml/PanelFrame.qml` |
| `.btn` / `.tool-btn` | `qml/AppButton.qml` / `qml/ChipButton.qml` |
| `.flow-stage` / `.canvas-frame` / `.flow-switch` | `qml/FlowCanvasPanel.qml`（缩放/平移/全屏/流程切换） |
| `.flow-canvas` / `.fnode` / `.flow-wires` | `qml/FlowCanvasPanel.qml` / `qml/FlowNode.qml` |
| `.fn-head` / `.fn-pins` / `.pin-row` / `.pin-dot` | `qml/FlowNode.qml`（头部 + 按引脚数动态高度） |
| 引脚连线 / `.draft` / `.sel` | `qml/FlowCanvasPanel.qml`（输出→输入拖拽、选中连线警告色） |
| `#deleteWire` | 工具栏“删除连线” + Delete/Backspace |
| `.canvas-empty` 方案视图空状态 | `qml/FlowCanvasPanel.qml`（layers 图标 + 提示） |
| `.flow-props` 方案/流程属性 | `qml/SchemeProps.qml` / `qml/FlowProps.qml` |
| 选中节点 `--sel` 琥珀色 | `qml/FlowNode.qml` + `Theme.selection`（其余节点统一品牌青） |
| `.input` / `.range-row` / `.switch` | `qml/StyledField.qml`、`StyledSlider.qml`、`StyledSwitch.qml`、`StyledCombo.qml` |
| `#inspect-image` / `#inspect-3d` | `qml/InspectionCanvas.qml`（Canvas 复刻 2D/3D 取景器） |
| 内联 SVG 图标 | `qml/AgvIcon.qml`（Canvas + SVG path，颜色随主题） |

关键尺寸与设计稿一致：应用栏 60、主区标题栏 42、画布世界基准 760×340（随视口与缩放扩展）、
节点宽 132、头部 36、引脚行 18（locate/measure/defect 62、output 80、logic 98）、
画布与属性面板全高铺满、状态条 34；配色、2px 描边、发光与三色信号系统均使用同一组令牌。
设计稿使用 IBM Plex 字体，本机未安装时按 CSS 回退栈落到
`Microsoft YaHei UI / Arial / Consolas`（`Theme.qml` 顶部有说明）。

已实现的交互：多流程新建/删除/切换、方案视图（清空画板 + 方案属性）、流程属性（名称/版本/模式/重试/超时）、
方案属性（Modbus TCP/节拍/自动保存/统计）、点击画布空白取消选中、工具箱拖拽（幽灵跟随 + 世界坐标落点）、
输出引脚拖到输入引脚连线（输入单连接、输出可扇出、重复/替换提示）、点击连线选中并用工具栏/Delete 删除、
画布平移（平移时节点不响应拖拽）、运行/暂停/停止（连线流动、判定与计数更新）、工具搜索、
拖拽入画布、节点拖拽与键盘微调、画布滚轮缩放与平移、画布全屏、
侧栏折叠与自动收起、参数基本/高级/通信三页、滑块/下拉/开关/XYWH 编辑、重置与应用、
深浅主题、文件菜单与工程存取。

启动、新建工程与新建流程均只生成一条空流程，不自动预置示例工具与连线；画布需要用户从工具箱主动添加工具。
Studio 不内置任何演示工具，所有工具均来自 `agv_toolbox` 的插件（`.agvt` + `tool.json`）。

## AGV 框架集成点

| 界面概念 | 框架对象 / API |
| --- | --- |
| 工程 | 根 `agv::core::Process`（其子过程即流程）+ 独立的 2 线程 `agv::core::Engine` |
| 流程（画布下拉项） | 根 `agv::core::Process`，别名即流程名 |
| 画布容器 | `agv::core::Process`（root process） |
| 节点 | `agv_toolbox` 插件工具（由 `ToolFactory` 从 `.agvt` 动态库创建） |
| 连线 | `Tool::connect(sink, SourcePin*)`；引脚元数据来自插件工具自身的 `declareSinkPins/declareSourcePins` |
| 参数 | `Tool::declareProperty / propertyInt / setPropertyFloat …` |
| 节点位置 | 隐藏属性 `ui.x` / `ui.y`（随拓扑持久化） |
| 保存/打开 | `Process::serializeToBytes` / `loadBytes(..., ToolFactory*)` + JSON 元数据头，一次保存整棵流程树，扩展名 `.agvflow` |
| 流程/方案属性 | 根 `Process` 别名 + 文档级 `FlowMeta` / `SchemeMeta`（JSON 段随工程持久化） |
| 运行 | 当前流程的 `Process::run(ExecutionScope&)`，每帧同步执行一次完整拓扑 |
| 参数面板 | Tool 属性反射（`propertyMetadata`）+ 插件 GUI/QML 面板 |
| 工具目录 | `AgvToolPluginManager` 读取 `.agvt` 导出元数据（`tool.json` 描述 clsid/显示名/分类/typeKey） |

节点卡片标题为工具实例名（`agv::core::Tool::name`），第二层为工具功能显示名（插件 `displayName`），
左上角图标取自插件 `tool.json` 的 `icon`（未声明时按 `typeKey` 回退到 AgvIcon 图标表）；
参数面板对非插件属性走通用属性编辑，有 GUI 插件的工具则把宿主区域交给插件自绘面板
（`PropertyPanel.bodyArea` 的 `pluginHost`）。插件面板顶部统一提供工具名称编辑（`ToolViewModel::setToolName`
写回 `Tool::name`，支持 UTF-8 中文）；改名成功后经 `StudioDocument::setToolNameChangedHandler` 刷新画布节点标题与
属性面板标题，当前面板保持不重建以保留编辑现场。

### 界面分层（MVVM）

Studio 与工具面板统一遵循 [`docs/02-architecture/ui-mvvm-convention.md`](../../docs/02-architecture/ui-mvvm-convention.md)：

- **View**：`qml/*.qml` 只绑定 `studio` 的纯 Qt 属性/命令与 `AgvUiKit` 控件，不接触 `agv::core`
  （`style_check.py` 的 `UI_CORE_COUPLING` 规则拦截）。
- **ViewModel**：`studio_controller.*`（`StudioController`）是 Studio 的根视图模型，负责把 `StudioDocument`
  中的 `Process`/`Tool` 投影为 `QVariantList`/`QVariantMap` 并翻译界面命令；`studio_document.*` 持有领域对象与引擎。
- **插件面板**：`StudioController` 通过 `AgvToolPluginManager` 创建 QML 面板；工具侧插件工厂再为其构造面板
  ViewModel（`<tool>_panel_controller.*`）注入 QML；宿主边界用 `source/agv_toolbox/viewmodel/core_tool_view_model.h`
  的 `CoreToolViewModel` 把 `core::Tool*` 包装成纯 Qt 的 `ToolViewModel` 交给 GUI 插件（插件不接触 core），
  其余领域适配器位于 `source/agv_toolbox/viewmodel/`。

## 命令行参数

| 参数 | 作用 |
| --- | --- |
| `--selftest` | 无界面自检：加载插件工具，连接并执行一帧 Process + 拓扑序列化往返 + 引脚连接/断开 + 流程增删 + 启动空流程往返，输出 PASS/FAIL |
| `--shot <png>` | 启动后抓取窗口截图并退出（用于视觉回归） |
| `--shot-delay <ms>` | 截图延迟，默认 1400 |
| `--autoplay` | 启动后自动进入运行态（截图验证用） |
| `--light` | 以浅色主题启动 |
| `--flow <index>` | 启动后切换到指定流程（视觉回归） |
| `--scheme` | 启动后进入方案视图 |
| `--ui-editor` | 启动后进入用户界面编辑面板（与流程编辑 Body 互斥） |
| `--lang <zh_CN\|en>` | 界面语言，默认 `zh_CN`（中文）；`en` 显示英文源文，也可点击顶栏「中 / EN」即时切换 |
| `--click <x,y>` | 注入一次窗口内点击（DIP 坐标，视觉回归） |
| `--hold` | 配合 `--click` 保持按下，用于光标/拖拽回归 |
| `--drag <x1,y1,x2,y2>` | 注入一次窗口内拖拽（DIP 坐标，引脚连线回归） |
| `--key <Delete/Backspace>` | 注入一次按键（配合 `--click` 验证删除连线） |
| `--flow-menu` | 启动后展开流程下拉（视觉回归） |
| `--canvas-zoom <factor>` | 启动后设置画布缩放（0.4–2.0） |
| `--pan` | 以平移模式启动画布 |
| `--param-tab <0-2>` | 启动后切到指定参数页（0 基本 / 1 高级 / 2 通信） |
| `--full-panel <canvas>` | 启动后进入画布全屏 |
| `--fullscreen-exit` | 配合 `--full-panel`：进入后再退出，验证布局还原 |

## 快捷键

| 快捷键 | 动作 |
| --- | --- |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S / Ctrl+W | 新建 / 打开 / 保存 / 另存为 / 关闭 |
| Ctrl+B / Ctrl+I | 折叠工具箱 / 工具属性 |
| Ctrl+U | 在「流程编辑」与「用户界面编辑」之间切换 |
| Ctrl + = / Ctrl + - / Ctrl + 0 | 画布放大 / 缩小 / 适应 |
| Delete / Backspace | 删除选中的连线（焦点不在输入框时） |
| Esc | 退出全屏 / 退出平移模式 |

## 目录

```
source/agv_studio/
├── main.cpp                 应用入口、截图/自检开关、日志落 stderr
├── studio_controller.*      QML 门面：文档投影、编辑动作、运行计时器
├── studio_document.*        根 Process 与 Engine 持有者 + 插件工具/流程/元数据管理
├── agv_tool_plugin_manager.* 加载 agv_toolbox 插件（逻辑 + GUI）与元数据本地化
└── qml/                     主题、组件、面板与主窗口（平铺 QML 模块）
```

## 已知限制

- 指针语义：普通模式画布为箭头、节点为 `Qt::SizeAllCursor`、捉住节点时握拳；平移模式下画布与节点均为
  张开手掌，按下拖动立即握拳；退出平移后恢复箭头与 `SizeAll`。
- “更换模板图像”是占位提示；模板图像尚未接入方案资源库。
- 运行结果来自实际插件工具的 `requestOutputData` 输出引脚，判定栏的匹配分/坐标/缺陷数等演示字段固定为 0。
- 工程文件为“JSON 元数据头 + 根 Process 拓扑”：可保存多流程与方案/流程属性。本次引脚布局升级后，
  旧版节点（104×58、固定 `In/In2/Out`）保存的 `.agvflow` 会被 TopologyCodec 的引脚布局校验拒绝，
  需用新版本重建流程；更早只保存单条 Process 的文件同样不兼容。
- 为对齐设计稿，界面文案为中文；当前未建立翻译工程，这与仓库“英文源文 + tr()”的
  约定存在偏差，属于本项目的明确取舍。
