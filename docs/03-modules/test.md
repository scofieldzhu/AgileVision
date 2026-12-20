# test 模块

演示/冒烟测试可执行程序，由顶层选项 `AGV_BUILD_TESTS`（默认 ON）控制是否构建。链接 basic + core，Debug 产物为 `test_d.exe`。**未使用任何第三方测试框架**（无 gtest/catch2），本质是手工 demo。

## 文件

| 文件 | 职责 |
| --- | --- |
| `test.cpp` | main 入口 |
| `test_solution.h/.cpp` | `Test_Solution()` 演示场景 |

## test.cpp

- 设置 `spdlog::set_level(trace)`（日志级别配置，符合规范例外）。
- 调用 `Test_Solution()` 后正常返回退出（已移除无限 sleep 循环）。

## Test_Solution() 演示流程

全局静态：`ToolFactory sToolFactory`、本地 2D 图像工具 CLSID `dbd43f17-8e6d-4776-b383-a73b75b20601`、引脚键 `ImagePath`/`DirType`/`ImageData`、`sExecDir`。

1. `ExecutableDirectory()` 获取可执行文件目录 `sExecDir`（Windows 使用 `GetModuleFileNameA`，Linux 读取 `/proc/self/exe`，其他平台回退当前目录）。
2. `InitToolFactory()`：遍历目录下的 `.agvt` 工具文件，调用 `sToolFactory.loadToolFile()` 动态加载。
3. `InitProcess()`：`sToolFactory.createTool(clsId, uid)` 创建工具；空返回时记录告警并跳过，用 `setPropertyString/setPropertyInt` 设置属性 `ImagePath`（`ImageCalib.bmp`）、`DirType`（0），`p->appendTool(local_image)`。属性由工具声明，插件未迁移时调用返回 false 并记录告警。
5. 构造根 `Process` 与 `Engine(3)`，`InitProcess(&root)`，`engine.commit(&root) + wait` 运行。

## 演示的 API 用法

- `ToolFactory::loadToolFile` / `createTool`
- `Engine::commit` / `wait` 与根 `Process`
- `Process` / `Tool` 的层级操作
- `Tool::setPropertyString` / `setPropertyInt`（属性按 key 写入，由工具声明）
- `NewUid()`（`basic/str_util.h`）生成 UID
- `AGV_LOG_TRACE`

## 运行前提

程序依赖外部 `.agvt` 工具插件文件与 `ImageCalib.bmp` 图像，需放置在可执行文件目录才能完整运行。当前测试不依赖 OpenCV（注释中保留 `cv::waitKey`），保留为后续视觉测试入口。

`CMakeLists.txt` 使用 `add_executable(agv_demo)`（非 `agv_add_module`），安装到 `<prefix>/bin/`。
