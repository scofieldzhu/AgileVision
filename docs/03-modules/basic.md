# basic 模块

基础设施层，命名空间 `agv`，编译为 `agile_vision.basic` SHARED 库。全部类型在 `agv` 根空间。

## 文件与职责

| 文件 | 核心类型 | 职责 |
| --- | --- | --- |
| `basic_typedef.h` | `Byte`、`ByteBuffer`、`MultiByteBuffers`、`String` 等 | 字节/字符串类型底座 |
| `image_data.h` | `ImageData`（`AGV_PACKED`）、`ImageHandle` | 通用图像描述结构；自持有像素所有权的图像句柄 |
| `cross_platform.h` | 平台宏、打包宏 | 平台检测与字节对齐统一收口 |
| `export_macro.h` | `AGV_WIN_DLL_*`、`AGV_EXTERN_C_*` | 基础导出/C 接口宏 |
| `basic_export.h` | `AGV_BASIC_API` | 基础模块 API 宏（含内嵌基础工具） |
| `log_service.h` | `AGV_LOG_*`、`GetLogger()`/`SetLogger()` | 全项目统一日志门面 |
| `str_util.h/.cpp` | `ToString` / `ToInt32` / `ToWide` / `NewUid` 等 | 数值解析、编码转换、ASCII 大小写、UID 生成 |
| `time_util.h/.cpp` | `TimeTracker`、`Timestamp` | 毫秒级计时器、线程安全原子计数器 |
| `dbg_tracker.h/.cpp` | `DbgTracker`、`_AUTO_FUNC_TRACK_` | RAII 函数进入/离开跟踪 |
| `thread_pool.h/.cpp` | `ThreadPool` | 固定 worker 数任务队列 |
| `id_seed.hpp` | `IdSeed<T>` | header-only 无符号整型 ID 生成器 |
| `win_header.h` | — | 统一 Windows 头入口 |

## 类型体系

`basic_typedef.h` 定义（均在 `namespace agv`）：

- 字节原语：`Byte = std::byte`、`BytePtr`、`ConsBytePtr`、`ByteBuffer = std::vector<std::byte>`。
- 尺寸常量：`kIntSize`、`kUIntSize`、`kFloatSize`。
- 业务别名：`Time = uint64_t`、`MultiByteBuffers = std::vector<ByteBuffer>`、`String = std::string`、`MultiString`。

`ImageData`（`image_data.h`，`AGV_PACKED`）：`width/height`（uint32）、`pixel_format`（uint16，`PixelFormat`）、`flags`（bit0 planar / bit1 padded / bit2 big-endian）、`plane_count`、`planes[3]`（每平面 `data/stride/size`）；像素为借用指针，由调用方或 DataBuffer 的 owner 表保活。`ImageHandle` 组合 `ImageData` 与 `std::shared_ptr<void> owner`，复制/移动共享像素所有权，供跨阶段安全传递图像。

## 平台与打包宏

`cross_platform.h` 是平台判断的唯一收口：

- 平台：`PLATFORM_WIN`、`PLATFORM_LINUX`、`PLATFORM_UNKNOWN`。
- 打包：`AGV_PACK_PUSH`、`AGV_PACK_POP`、`AGV_PACKED`（Linux 为 `__attribute__((__packed__))`）。

业务代码不直接判断 `_MSC_VER` / `__GNUC__`，一律使用上述宏（编码规范 §10.2）。

## 日志

`log_service.h` 提供 `AGV_LOG_TRACE/DEBUG/INFO/WARN/ERROR/CRITICAL` 六个宏，统一经 `agv::GetLogger()` 记录；`details::SetLogger()` 可注入自定义 logger，未注入时使用 spdlog 默认 logger。规范 §12 要求：业务代码禁止直接调用 `spdlog::xxx`，日志消息用英文。

## 字符串编解码

`agv` 里没有专门的字符串类型：业务与领域模型直接用 `String`（= `std::string`，UTF-8 契约）。字节流侧只需要一对自由函数，位于 `basic/portable_stream.h`：

| 接口 | 语义 |
| --- | --- |
| `detail::WriteString(ByteBuffer&, std::string_view)` | 写 `STRP` 帧：12 字节帧头 + `[uint32 字节数][UTF-8 字节]`，单趟写入 |
| `detail::ReadString(ConsBytePtr, size_t, std::string&)` | 反向解析，返回消费字节数；失败返回 0 且**不修改目标字符串**（先校验后提交） |

`Text`、`VecProxy<std::string>`、`DictProxy`、`GlobalVariable` 都直接调用这两个函数，不再为每个字符串构造一次性包装对象；帧格式与魔数 `STRP` 保持不变。

## str_util（字符串工具）

自由函数，`namespace agv`，随 `agile_vision.basic` 导出：

| 组 | 接口 | 语义 |
| --- | --- | --- |
| 数值 | `ToString(T)`、`ToInt32/ToUInt32/ToInt64/ToUInt64/ToDouble` | `to_chars`/`from_chars` 实现，**不受全局 locale 影响**；解析必须整串消费，失败返回 `std::nullopt`；浮点用最短可逆表示 |
| 编码 | `ToWide`、`ToUtf8` | UTF-8 ↔ `wchar_t`（Windows 为 UTF-16、Linux 为 UCS-4），支持非 BMP 码点；非法序列返回空并记日志，**不抛异常** |
| 本地代码页 | `AcpToUtf8`、`Utf8ToAcp` | 本地代码页是 Windows 概念，其他平台返回空并记日志 |
| 大小写 | `ToLowerAscii`、`ToUpperAscii` | 只转换 ASCII 字母，UTF-8 多字节序列原样保留，不使用 locale |
| UID | `NewUid()` | RFC 4122 v4，小写 `8-4-4-4-12`，各平台格式一致 |

## 并发与 ID

- `ThreadPool`：构造启动固定数量 worker，`tryEnqueue(task_func&&)` 投递并返回是否被接受（池停止时 false），`enqueue()` 为忽略返回值的封装；`isWorkerThread()` 供调用方判断当前线程是否属于本池（避免同池等待饥饿）；析构停止并 join。
- `IdSeed<T>`：模板参数限无符号整型，`next()` 递增、溢出回绕到初始值；**非线程安全**。
- `Timestamp`：`std::atomic_uint64_t value_`，`next()/force()/value()` 原子操作，**线程安全**。
- `DbgTracker`：RAII，构造 `AGV_LOG_TRACE` 记录 Enter，析构记录 Leave 与耗时；`_AUTO_FUNC_TRACK_` 宏一行启用。

## DirectedGraph

header-only 邻接表有向图 `template<class VDT, class ADT, class VKT=string>`：

- 顶点/弧数据需可默认构造且可拷贝赋值（concept 约束）。
- API：`addVertex`、`getVertexData`、`removeVertex`、`existVertex`、`addArc`、`removeArc`、`existArc`、`getVertexArcs`、`checkCycle`、`clear`。
- 算法：DFS 连通分量、`checkCycleImpl` 判环。
- 被 core 的 `RelationshipNetwork` 用作工具依赖图。

> 注意：`addVertex` 实现中 `if(!existVertex(key)) { return; }` 的条件疑似颠倒（详见 [已知问题](../06-reference/known-issues.md)）。
