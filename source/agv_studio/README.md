# AGV Studio

基于 **Qt 6.8 / QML** 的流程编排工作台，界面按 [`docs/design/agv-studio-impact.html`](../../docs/design/agv-studio-impact.html)
1:1 还原；数据层直接使用 **AgileVision** 的领域对象（`Solution → Procedure → Process → Tool`），
画布节点就是 Process 里的工具实例，连线就是 Pin 绑定，参数就是 Tool 属性。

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

设计稿 `docs/design/agv-studio-impact.html` 的 **Instrument UI v2** 被拆成一组 QML 组件：

| 设计稿 | QML |
| --- | --- |
| CSS 颜色/字号/间距令牌 | `qml/Theme.qml`（单例，深/浅两套） |
| `.app` / `.app-bar` | `qml/Main.qml` / `qml/AppBar.qml` |
| `.panel` / `.panel-head` | `qml/PanelFrame.qml` |
| `.dock` / `.dock-head` | `qml/DockFrame.qml` |
| `.btn` / `.tool-btn` | `qml/AppButton.qml` / `qml/ChipButton.qml` |
| `.flow-canvas` / `.fnode` / `.flow-wires` | `qml/FlowCanvasPanel.qml` / `qml/FlowNode.qml` |
| `.input` / `.range-row` / `.switch` | `qml/StyledField.qml`、`StyledSlider.qml`、`StyledSwitch.qml`、`StyledCombo.qml` |
| `#inspect-image` / `#inspect-3d` | `qml/InspectionCanvas.qml`（Canvas 复刻 2D/3D 取景器） |
| 内联 SVG 图标 | `qml/AgvIcon.qml`（Canvas + SVG path，颜色随主题） |

关键尺寸与设计稿一致：应用栏 60、主区标题栏 42、画布 760×340、节点 104×58、
结果坞 318、状态条 34；配色、2px 描边、发光与三色信号系统均使用同一组令牌。
设计稿使用 IBM Plex 字体，本机未安装时按 CSS 回退栈落到
`Microsoft YaHei UI / Arial / Consolas`（`Theme.qml` 顶部有说明）。

已实现的交互：运行/暂停/停止（画布连线流动、判定与历史更新）、工具搜索、拖拽入画布、
节点拖拽与键盘微调、侧栏折叠与自动收起、参数基本/高级/通信三页、滑块/下拉/开关/XYWH 编辑、
重置与应用、2D/3D 切换、十字线/检测框开关、缩放、深浅主题、文件菜单与工程存取。

## AGV 框架集成点

| 界面概念 | 框架对象 / API |
| --- | --- |
| 工程 | `agv::core::Solution`（2 线程 Engine） |
| 流程 | `agv::core::Procedure` |
| 画布容器 | `agv::core::Process`（root process） |
| 节点 | `agv::studio::StudioTool`（`agv::core::Tool` 子类，7 种 clsid） |
| 连线 | `Tool::connect(sink, SourcePin*)`，节点带两个可选输入 `In` / `In2` |
| 参数 | `Tool::declareProperty / propertyInt / setPropertyFloat …` |
| 节点位置 | 隐藏属性 `ui.x` / `ui.y`（随拓扑持久化） |
| 保存/打开 | `Process::serializeToBytes` / `loadBytes(..., ToolFactory*)`，扩展名 `.agvflow` |
| 运行 | `Process::run(ExecutionScope&)`，每帧同步执行一次完整拓扑 |
| 参数面板 | `studio_schema.cpp` 静态 schema + Tool 属性反射 |

演示工具（`studio_tool.cpp`）只负责按拓扑序调用 `FrameSimulator` 产生一帧的
定位得分/坐标、测量值、缺陷数，最终由 Logic 工具汇总 OK/NG；接入真实算法时替换
`requestOutputData` 即可，UI 与持久化层不需要改动。

## 命令行参数

| 参数 | 作用 |
| --- | --- |
| `--selftest` | 无界面自检：跑一帧 Process + 拓扑序列化往返，输出 PASS/FAIL 并以退出码返回 |
| `--shot <png>` | 启动后抓取窗口截图并退出（用于视觉回归） |
| `--shot-delay <ms>` | 截图延迟，默认 1400 |
| `--autoplay` | 启动后自动进入运行态（截图验证用） |
| `--light` | 以浅色主题启动 |

## 快捷键

| 快捷键 | 动作 |
| --- | --- |
| Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S / Ctrl+W | 新建 / 打开 / 保存 / 另存为 / 关闭 |
| Ctrl+B / Ctrl+I | 折叠工具箱 / 工具属性 |

## 目录

```
source/agv_studio/
├── main.cpp                 应用入口、截图/自检开关、日志落 stderr
├── studio_controller.*      QML 门面：文档投影、编辑动作、运行计时器
├── studio_document.*        Solution/Procedure/Process 持有者 + FrameSimulator
├── studio_tool.*            演示 Tool：引脚、属性声明、执行钩子
├── studio_schema.*          7 类工具的 clsid、显示名与参数模式
└── qml/                     主题、组件、面板、结果坞与主窗口（平铺 QML 模块）
```

## 已知限制

- 当前 UI 未开放“手动拉线”交互：默认 6 节点拓扑与新增节点的连线由文档层维护，
  新增节点会提示“节点未连接”；连线编辑属于下一阶段。
- “更换模板图像”是占位提示；模板图像尚未接入方案资源库。
- 演示结果为确定性随机模拟，不代表真实视觉算法精度。
- 为对齐设计稿，界面文案为中文；当前未建立翻译工程，这与仓库“英文源文 + tr()”的
  约定存在偏差，属于本项目的明确取舍。
