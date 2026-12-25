# 序列化体系

## 6.1 后端选择

序列化后端固定为**内嵌几何代理（proxy）**，无外部依赖：底层使用 `agile_vision/graphics/graphics.h` 的 Proxy 系列，拓扑帧由 `core/serialization_frame.h` 直接定义，不再有后端宏分支。

原先的 `AGV_SERIALIZER_BACKEND` 选项与 `core/serialize_policy.h` 已删除（长期无调用方）。Protobuf 契约仍保留在 `package/` 下，作为未来第二后端的规划，接入方式见 [扩展指南](../05-development/extension-guide.md) §10.3。

**拓扑帧例外**：`Process/Tool` 的拓扑序列化已改用 `core/serialization_frame.h` 定义的小端版本化帧，不再包在后端宏里；`DataSpec/DataBuffer/ToolProperty` 等底层改用 `basic/portable_stream.h` 的小端版本化 Proxy 帧，作为不透明字段嵌入拓扑帧。这样后端宏未定义时也不会出现函数无返回值的隐患。

## 6.2 统一签名约定

| 函数 | 签名 | 语义 |
| --- | --- | --- |
| 序列化 | `ByteBuffer serializeToBytes() const` | 返回完整字节流 |
| 反序列化 | `size_t loadBytes(ConsBytePtr buffer, size_t size)` | 返回**已消费字节数**，失败返回 0 |

`loadBytes` 返回消费字节数是整套协议可组合的关键：外层按顺序调用各成员的 `loadBytes` 并用返回值推进缓冲区指针。

## 6.3 自定义二进制协议（graphics Proxy 系列）

协议特点：每类自带可识别帧头与固定小端编码，按声明顺序拼接，可由 `loadBytes` 返回值组合。

统一帧头为 12 字节 `[uint32 magic][uint32 version=1][uint32 payload_size]`，字段均为小端；`payload_size` 只约束本帧，外层可继续拼接后续帧。魔数按 ASCII 小端排列，便于直接检查字节流前缀。

| 类型 | 魔数 | 载荷编码 |
| --- | --- | --- |
| 字符串（`WriteString`/`ReadString`） | `STRP` | `[uint32 字节数][UTF-8 字节]` |
| `ArrayX<T,N>` | `ARRX` | N 个标量，按 `sizeof(T)` 小端写出 |
| `ElementProxy<T>` | `ELMP` | 单个标量小端（T 为算术类型且 ≥4 字节） |
| `VecProxy<E>` | `VECP` | `[uint32 元素数][元素字节流依次拼接]`；算术元素用小端标量，复杂元素逐个 `serializeToBytes` |
| `DictProxy<K,V>` | `DCTP` | `[uint32 数量][key 段帧][value 段帧]`，key/value 各用 VecProxy 编码 |
| `Rect<T>` | `RECT` | 左上点帧 + 尺寸帧 + `float` 小端角度 |
| `ProxyCombine<A,B,Ref>` | 无 | A、B 字节流顺序拼接；`Ref=true` 时持成员引用，用于直接读写宿主字段 |

编码工具集中在 `basic/portable_stream.h`（`agv::detail::WriteScalar/ReadScalar/WriteScalarArray/ReadScalarArray/WriteUxx/ReadUxx/WriteFrameHeader/ReadFrameHeader/WriteFramedBytes/ReadFramedBytes`），所有 Proxy 复用同一套判定逻辑；`WriteScalarArray/ReadScalarArray` 在本机小端且非 bool 时对连续数组整段复制（`AppendBytes`/`std::memcpy`），bool 继续保持 0/1 规范化，大端端序走逐元素小端转换。DataBuffer 的 int/float/bool 基础段与图像平面的 stride/size 对都已改走数组接口；图像元数据仍需逐记录处理。`loadBytes` 只消费自身帧并返回消费字节数，因此可安全用于组合帧。`core/serialization_frame.h` 不再保留第二套端序/帧头实现：U8/U32 读写通过 `using` 复用 `agv::detail`，帧头读写委托通用版本区间校验，只保留拓扑帧自己的版本范围、字段长度上限与 Pin/属性段格式逻辑。

设计核心是**存储与序列化职责分离**：每个 Proxy 模板带 `bool Ref` 参数，在“拥有数据（false）”与“引用现有数据（true）”两种特化间切换。`Ref=true` 特化把实现委托给静态 `SerializeToBytes/LoadBytes`，让实体类在序列化时把成员“喂”给临时代理对象。约束由 C++20 concept（`is_serializable.hpp`）表达。

多态反序列化：`VecProxy<E*>` 依赖 `DefaultCreator<E*>::Create()` 特化创建元素。方案的根过程列表不再走 `VecProxy`，而是由 `TopologyCodec` 直接编码/重建。

## 6.4 各核心类的持久化内容

| 类 | 序列化内容 |
| --- | --- |
| `Process` | 拓扑帧：iid、alias + 每个工具帧（带长度前缀） |
| `Tool` | 拓扑帧：clsid、iid、name + 全部 Pin 规格（类型/DataSpec/alias/optional）+ 输入引脚绑定表 + 属性段（`PRPS`） |
| `ToolProperty` | 直接转发 `data_buffer_.serializeToBytes()`，作为属性段的载荷 |
| `DataBuffer` | `DATB` 帧：`[DataSpec 帧][uint32 基础段字节数][基础段][字节表帧][uint32 value_size]`；int/float 基础数组按小端整段复制，ImageData 仅存元数据（不写入进程内 `data` 指针） |
| `DataSpec` | `ARRX` 帧打包 `{data_type, arry_size}` 两个 `uint32` 小端值（v9 起） |
| `GlobalVariable` | `GLBV` 帧：`[uint32 类型][值]`；bool 1 字节、int/float 小端标量、string 内嵌 `STRP` 帧 |
| `Document` | `.agvflow`（`AGVD` 帧，版本 1）：`[name][version][description][uint32 全局变量数][各 GLBV 字节段][根 Process 拓扑帧字节段]`；根对象由 Document 持有 |

`Document` 使用独立的 `AGVD` 文档帧（`kDocumentFormatVersion = 1`），不是 `AGVT/AGVP` 拓扑帧；`saveToFile/loadFromFile` 以 `.agvflow` 为扩展名。文档帧内嵌一个完整的根 `Process` 拓扑帧和全局变量列表，`loadBytes` 失败时文档内容保持不变。项目尚未发布，当前只接受 Document v1 + 内嵌拓扑 v9 的当前组合；未来版本或旧拓扑明确拒绝。等有正式发布需求后再增加版本化迁移路径。旧 Studio `AGVSTUDIO3` .agvflow 不作为 `AGVD` 旧版本处理。

### 6.4.1 编解码器与领域对象的边界

拓扑帧的读写在 `core/topology_codec.h/.cpp` 的 `TopologyCodec` 里，领域对象（`Process/Tool`）只保存数据与执行逻辑：

- `TopologyCodec::Write(const T&)` / `Read(buffer, size, T&, ToolFactory*)` 是通用入口，`T` 为 `Process` 或 `Tool`。
- 领域对象上的 `serializeToBytes()/loadBytes()` 保留为**兼容门面**，内部只有一行转发；新代码应直接用编解码器。
- 编解码器是 `Tool/Process` 的 friend，直接读取其私有结构；引脚数据（`SourcePin::dataBuffer()`）不在任何编码路径上，这一点由编码器只读取 Pin 的 `spec()/alias()`（以及 SourcePin 的 owner）元数据、不读取 `DataBuffer` 从结构上保证。
- 这样替换后端（例如 protobuf）只需新增一个编解码器实现，不必改领域对象。

### 6.4.2 拓扑帧格式

所有拓扑帧共享 12 字节头：`[uint32 magic][uint32 version][uint32 payload_size]`，统一小端编码。当前为第一代格式 `version=9`（尚未发布，字段仍在收敛）；`kTopologyMinVersion == kTopologyVersion`，读取端只接受当前版本，不保留旧版本兼容分支。**引脚数据是瞬时值，不落盘**。当前魔数只有 AGVP/AGVT（过程/工具），避免误判。

- 字符串与字节段：`[uint32 长度][字节]`，长度超过 64 MiB 或超出剩余缓冲区即判为畸形。
- 工具帧的 Pin 表（只含输入/输出）：`[key][type:uint8][spec 字节段][alias][optional:uint8]`；type 仅允许 0=input、1=output。
- 工具帧的绑定表：`[sink_key][source_iid][source_key]`，由所属 Process 在全部工具重建后统一调用 `connect` 重连。
- 工具帧尾部固定为属性段：`[uint32 magic=PRPS][uint32 property_count]`，每条为 `[key][spec 字节段][alias][值字节段]`。
- 进程帧尾部固定为子过程段：`[uint32 magic=PCGM][uint8 has_children]`，有子节点时续写 `[uint32 child_count][Process 帧...]`。
- 当前格式没有旧版尾部段/旧版属性引脚记录的读取分支；尾随未消费字节判为畸形。
- 递归防护：`TopologyContext` 限制子过程树深度 16 层、节点总数 256；超限在序列化与反序列化两端均拒绝，避免畸形帧导致栈溢出或超大分配。
- 帧总大小上限 256 MiB；版本/魔数不匹配返回 0。
- 计数字段在分配前校验：进程内工具数 ≤ 4096、单工具 Pin 数 ≤ 256、连接数 ≤ 4096，且必须不超过剩余字节可容纳的最小记录数；解析入口捕获异常并返回 0，不向调用方抛出内存异常。
- 读取采用两遍式：第一遍完整解析并校验（Pin/属性规格与载荷、连接类型、clsid/iid 唯一性），第二遍才写回 Tool 的 iid/name/Pin/属性并重建连接；校验失败时保留调用前 Process/Tool 内容。工厂非空时严格为每个工具创建新实例（不再回退旧实例）；工厂为空时按 iid 复用已有工具，成功后按帧顺序重排并移除多余工具、清掉帧外旧连接。跨宿主 Process 的 Pin 连接在 `Tool::connect` 阶段即被拒绝，因此不需要在帧内编码跨过程边。

反序列化入口为 `loadBytes(buffer, size, ToolFactory*)`，旧双参数重载保留（factory 为空时只能复用已存在的同 iid 工具）。`ToolFactory::registerCreator()` 支持注册进程内工具类型，DLL 加载方式不变。

## 6.5 持久化边界与缺口

当前覆盖链路：`Process → Tool → {Pin | ToolProperty} → DataBuffer → DataSpec`，并递归覆盖 `Process → 子 Process` 子过程树（任意层级）。

未覆盖 / 需注意：

- 拓扑帧与底层 Proxy 帧均不支持旧版无魔数字节流的自动迁移，格式切换需重新保存方案。
- 底层 Proxy 帧与拓扑帧各自带魔数/版本；嵌套时由外层不透明携带，解析按各自帧头独立完成。
- `ImageData` 的像素指针是进程内借用地址，序列化只保留 `pixel_format/width/height/flags/plane_count/stride/size` 元数据，加载后指针置空；像素需通过 `serializeImagePixels/loadImagePixels` 显式往返。
- `ToolFactory` 已支持 v2 元数据协商与 Pin 清单反射（见 [扩展指南](../05-development/extension-guide.md)）。

## 6.6 Protobuf 规划（package 模块）

`package/` 下已有 5 个 `proto3` 消息契约，包名 `agile_vision`，依赖链 `process → tool → tool_pin → {common, data_buffer} → common`：

| 文件 | 定义 |
| --- | --- |
| `common.proto` | `pbDataType`、`pbDataSpec`、`pbIntList`、`pbImage` |
| `data_buffer.proto` | `pbDataBuffer`：ds + 五种 repeated 字段（fl/il/bl/sl/ml） |
| `process.proto` | `pbProcess`：iid、alias、repeated pbTool |
| `tool.proto` | `pbTool`：clsid、iid、name、三个 pin map、process_iid_list |
| `tool_pin.proto` | `pbToolPin`、`pbProduceInfo`、`pbPropPin`、`pbOutputPin`、`pbInputPin` |

状态：`.proto` 仅作为数据契约存在，CMake 未接入 `protobuf_generate()`，`AGV_REQUIRE_PROTOBUF` 默认 OFF 且探测为 QUIET。接入时需在 package 模块生成 C++ 代码并实现与领域对象的转换层。详见 [package 模块](../03-modules/package.md) 与 [扩展指南](../05-development/extension-guide.md)。
