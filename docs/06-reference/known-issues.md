# 已知问题与技术债

本文汇总源码阅读中发现的实现缺口、疑似缺陷与演进方向。**“疑似”项为基于源码的推断，需在实际修改前复核**。

## 11.1 占位与未实现

| 项 | 位置 | 状态 |
| --- | --- | --- |
| `package` | `package/` 下 `package.h/.cpp` | 仅 MIT 许可证头，无类定义（原 `bytes_writer`/`compressor` 空壳已删除） |
| `protobuf_generate()` | `package/CMakeLists.txt` | 未接入，5 个 .proto 仅作契约 |

## 11.2 序列化缺口

| 项 | 说明 |
| --- | --- |
| Pin 连接未持久化（已修复） | 拓扑帧已记录全部 Pin 规格与输入引脚绑定表，加载时经 ToolFactory 重建工具后统一重连，详见 11.5 第 10 组 |
| 协议平台相关（已修复） | 拓扑帧与底层 Proxy 帧均统一小端并带魔数/版本/长度上限；`ImageData` 仅序列化元数据，不写入进程内指针 |

## 11.3 疑似逻辑缺陷（待核实）

| 项 | 说明 |
| --- | --- |

## 11.4 遗留与待收敛

| 项 | 说明 |
| --- | --- |
| 图网络未联动（已收敛） | 已确立 Pin 直连为唯一运行时真相源；判环并入执行计划：`Process::execute()` 在进入工具循环前编译/复用计划（Engine 循环入口先 `validateExecutionPlanRecursive()`），检测到回路时本次工作失败且不执行任何工具。拓扑/配置序/并行层由 `ProcessRunMode` 选择（历史见 change-history） |
| DataBuffer 原始指针/引用访问器（兼容保留） | `getXxxPointer/getStringValue/getAllBytesValues/getImageValue` 已标记 `[[deprecated]]`，内部调用已迁移到值拷贝/句柄接口；保留兼容窗口，计划下个主版本删除 |
| 线程模型与生命周期 | 配置写入/结构编辑/stopLoop 已补原子门禁与契约，但公开 `begin/end`、返回裸指针/引用的 API 仍要求调用方自行保证结构静止与对象存活；详见 execution-and-scheduling §4.10 |
| 文档/CI 覆盖 | 部分文档仍与实现有偏差；Windows build 已加入 install 消费者验证，ASan 已扩到 agv_basic_test + agv_smoke_test；已加入 Linux 与 GCC TSan 工作流任务（首次远端结果待验证）；已有固定种子的反序列化变异测试，尚无 libFuzzer 级持续 fuzz |

## 11.5 已修复的问题（记录备查）

历次修复与重构的完整记录已拆分到 [变更与重构历史](change-history.md)（含第 14–87 组结构改造与 P0/P1/P2 收尾记录）。

## 11.6 演进优先级建议

1. **高**：接入 Protobuf 后端并补全 package 模块。
2. **中**：确认 Linux/TSan 工作流首次远端结果并修复平台问题；文档全量对齐。
3. **低**：为绘制图元与并发路径补充更多单元测试；对外声明线程契约并继续收紧裸指针/迭代器 API。
