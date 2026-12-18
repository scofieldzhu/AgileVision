# 已知问题与技术债

本文汇总源码阅读中发现的实现缺口、疑似缺陷与演进方向。**“疑似”项为基于源码的推断，需在实际修改前复核**。

## 11.1 占位与未实现

| 项 | 位置 | 状态 |
| --- | --- | --- |
| `package` | `package/` 下 `package.h/.cpp` | 仅 MIT 许可证头，无类定义（原 `bytes_writer`/`compressor` 空壳已删除） |
| `SyncProcedureTool` | `agv_toolbox/tools/sync_procedure/logic/` | 占位（无实现），clsid 待确认 |
| `protobuf_generate()` | `package/CMakeLists.txt` | 未接入，5 个 .proto 仅作契约 |

## 11.2 序列化缺口

| 项 | 说明 |
| --- | --- |
| Pin 连接未持久化（已修复） | 拓扑帧已记录全部 Pin 规格与输入引脚绑定表，加载时经 ToolFactory 重建工具后统一重连，详见 11.5 第 10 组 |
| 协议平台相关（已修复） | 拓扑帧与底层 Proxy 帧均统一小端并带魔数/版本/长度上限；`ImageData` 仅序列化元数据，不写入进程内指针 |

## 11.3 疑似逻辑缺陷（待核实）

| 项 | 说明 |
| --- | --- |
| `DirectedGraph::existArc` 依赖 `VKT::empty()` | 更换 key 类型时需保证有 `empty()` 成员（默认 string 满足） |

## 11.4 遗留与待收敛

| 项 | 说明 |
| --- | --- |
| 图网络未联动（已收敛） | 已确立 Pin 直连为唯一运行时真相源；判环并入执行计划：`Process::execute()` 在进入工具循环前编译/复用计划（Engine 循环入口先 `validateExecutionPlanRecursive()`），检测到回路时本次工作失败且不执行任何工具。拓扑/配置序/并行层由 `ProcessRunMode` 选择（历史见 change-history） |
| `_AUTO_FUNC_TRACK_` 宏 | 调试跟踪宏仍在使用，按规范逐步收敛（注释/命名/日志） |
| 授权头 Ratel 字样 | 部分文件头的 MIT 授权注释仍含 Ratel 字样（历史文本，与外部依赖无关） |
| `Tool::clone()` 基类实现 | 默认返回 `nullptr`，由需要的派生类重写；基类无法通用复制派生行为与引脚连接 |
| 全角文档路径 | 内嵌源码授权条款需对外分发前确认（Ratel 源码副本） |
| 线程模型与生命周期 | 配置写入/结构编辑/stopLoop 已补原子门禁与契约，但公开 `begin/end`、返回裸指针/引用的 API 仍要求调用方自行保证结构静止与对象存活；详见 execution-and-scheduling §4.10 |
| DataBuffer / ImageData 借用指针 | `getImageValue()` 返回的像素指针、`getXxxPointer/getStringValue/getAllBytesValues` 的生命周期由 owner 表保证，值离开 buffer/snapshot 后可能悬垂；需要自持有所有权的图像句柄或继续收紧 API |
| 插件边界（已加固，剩余维护成本） | 已补 `GetToolClsID` 空检查、插件调用/creator/销毁函数异常隔离、creator 返回 clsid 校验，并把插件加载/探针/构造移出工厂锁；插件静态元数据仍需与构造期声明双写（加载时探针校验），缺少异常插件的测试夹具 |
| Engine 边界语义（部分收敛） | 0 线程已钳制、`lastWorkId` 入队失败已回滚、按过程 `Wait` 对结果已淘汰的已完成工作返回 kOk；剩余：跨引擎提交与执行阶段检查窗口、`last_engine_` 裸指针地址复用 ABA、通用 `Engine::wait` 对淘汰结果返回 kNotFound（文档允许 WorkHandle）、循环默认零间隔失败继续、在 Engine 自身线程内析构未定义 |
| iid 唯一性 | 反序列化已拒绝重复工具 iid；运行时 `appendTool/appendChild` 仍未校验；按 iid 的查找/连接/等待依赖唯一性 |
| RelationshipNetwork | 与 Process 执行计划各有一套 Kahn 实现，生产执行路径不再调用它（测试/诊断使用） |
| 文档/CI 覆盖 | 部分文档仍与实现有偏差；CI 仅 Windows、ASan 只覆盖 agv_basic_test、跳过 install/消费者验证、无 Linux/TSan/fuzz |

## 11.5 已修复的问题（记录备查）

历次修复与重构的完整记录已拆分到 [变更与重构历史](change-history.md)（含第 14–59 组结构改造与 P0/P1/P2 收尾记录）。

## 11.6 演进优先级建议

1. **高**：接入 Protobuf 后端并补全 package 模块。
2. **中**：数据层所有权 API（DataBuffer/ImageData 自持有图像句柄）；插件边界测试夹具与静态元数据双写收敛；Engine 剩余边界语义（跨引擎窗口、结果表通用 wait、循环默认、自身线程内析构）；运行时 iid 唯一性约束；统一 RelationshipNetwork 与 Process 计划；补齐 Linux/TSan/install-consumer CI、ASan 扩展到引擎用例、反序列化 fuzz；文档全量对齐；补齐 agv_toolbox 占位工具（`SyncProcedureTool`）。
3. **低**：收敛 `_AUTO_FUNC_TRACK_` 调试宏；`DirectedGraph::existArc` 对 key 类型 `empty()` 的依赖改为模板约束；为绘制图元与并发路径补充更多单元测试；对外声明线程契约并继续收紧裸指针/迭代器 API；对外分发前确认内嵌源码授权条款。
