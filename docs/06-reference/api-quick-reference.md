# API 速查

按使用频率整理的扁平索引。类名前缀均为 `agv::core::`（另行标注者除外）。

## 工程与过程

| 类型 | 头文件 | 关键接口 |
| --- | --- | --- |
| `ProcessRunMode` | `core/core_typedef.h` | `kTopological`（默认）、`kConfiguredOrder`、`kParallelLayers`；由 `Engine::commit` 指定 |
| `Process` | `core/process.h` | `appendTool/insertTool/removeTool`（返回 bool，执行期间拒绝）、`appendChild/removeChild/clearChildren`（严格单父树：拒绝自引用/祖先环/已有父过程/运行中子过程）、`findTool/findChild/getRoot`、`serializeToBytes/loadBytes`、`isExecuting()`（无公共执行入口；同一过程同一时刻只能由一个 Engine 执行） |
| `Process` 子图 | `core/process.h` | `appendChild`、`removeChild`、`clearChildren`、`findChild(iid, recursive)`（const/非 const 重载）、`parent`、`getRoot` |

## 执行引擎

| 类型 | 头文件 | 关键接口 |
| --- | --- | --- |
| `Engine` | `core/engine.h` | `commit(p, cb, parent, mode)`（目标过程在其他引擎执行中返回 `kNullId`）、`commitWithResult(p, parent, mode)`（`WorkHandle` 持有结果，不受结果表淘汰影响）、`startLoop(p, LoopOptions)`、`stopLoop(p)`、`isLooping(p)`、`waitLoop(p, timeout)`、`runBatch(tasks)`、`cancel/wait/getResult` |
| `WorkHandle` | `core/engine.h` | `work_id`、`std::shared_future<WorkResult> result`、`isValid()` |
| `LoopOptions` | `core/engine.h` | `max_cycles`（0=无限）、`interval`、`stop_on_failure` |
| `ExecutionScope` / `AbortToken` / `LoopControl` | `core/execution_scope.h` | `engine`、`root_work_id`、`abort`、`loop`、`deadline`、`isExpired/isCancelled`；不再提供 thread-local 访问器 |
| `ThreadPool` | `basic/thread_pool.h` | `ThreadPool(n)`、`tryEnqueue(task)`、`enqueue(task)`、`isWorkerThread()` |

## 工具与插件

| 类型 | 头文件 | 关键接口 |
| --- | --- | --- |
| `Tool` | `core/tool.h` | `run()`/`run(ExecutionScope&)`、`connect(sink_key, SourcePin*)`（执行期间拒绝）、`getSinkPin/getSourcePin`、`propertyInt/Float/String/Strings`、`setPropertyInt/...`（执行期间拒绝）、`propertyMetadata()`、`hasProperty`、`resetProperty`、`propertyBytes/setPropertyBytes`、`declareSinkPins/declareSourcePins`（protected）、`sealPinLayout()`、`getClsGuid()=0`、`requestOutputData(ExecutionScope&)=0`、`kStatusPinKey` |
| `ToolFactory` | `core/tool_factory.h` | `loadToolFile(path)`（拒绝重复 clsid；静态元数据可选，提供时由探针校验，缺失时探针反射）、`createTool(clsid, iid)`、`getToolMeta/getAllToolMetas`、`registerCreator/registerMetadata`、`unloadToolFile`、`unloadAll`；公开接口线程安全 |
| `StringProcessTool` | `agv_toolbox/tools/string_process/logic/string_process_tool.h` | 继承 Tool，字符串触发器 |
| `WaitProcessTool` | `agv_toolbox/tools/wait_process/logic/wait_process_tool.h` | 继承 Tool，等待异步过程 |

## Pin 与数据

| 类型 | 头文件 | 关键接口 |
| --- | --- | --- |
| `PinDesc` | `core/pin_desc.h` | 值对象 `spec/alias/owner`，由三类引脚组合持有（无继承、无虚函数） |
| `SinkPin` | `core/sink_pin.h` | `bind(SourcePin*, PinKey)/unbind`、`source/sourceKey`、`optional`、`setDefaultValue`、`hasFallback`、`dataBuffer`、`desc` |
| `SourcePin` | `core/source_pin.h` | `mutableDataBuffer/dataBuffer`、`attach/detach/sinks`、`desc` |
| `PropertyDesc` / `ToolProperty` | `core/tool_property.h` | 属性描述（spec/alias/editor_hint）与值容器；由 Tool 声明，不参与数据流连接 |
| `PropertyEditorHint` | `core/core_typedef.h` | 属性面板提示：`kDefault/kFolderPicker/kExtensionMultiSelect` |
| `DataSpec` | `core/data_spec.h` | `data_type/arry_size`、`Single*/StaticArray/DynamicArray`、`compatibleWith`、`isStaticArray/isDynamicArray` |
| `DataBuffer` | `core/data_buffer.h` | `setIntValue/getIntValue/...`、`setImageValue`/`getImageHandle`（自持有 owner）、`getStringValueCopy`/`getAllBytesValuesCopy`（值拷贝）、`resize`、`valueSize`、`lastModifyTime`、`snapshot` |
| `ToolLinkage` | `core/tool_linkage.h` | `source`、`source_key`、`sink`、`sink_key`、`isValid` |

## 持久化

| 类型 | 头文件 | 关键接口 |
| --- | --- | --- |
| `TopologyCodec` | `core/topology_codec.h` | `Write(Process/Tool)`、`Read(buffer, size, T&, ToolFactory*)` |

## 公共类型（`namespace agv::core`）

| 类型 | 头文件 | 说明 |
| --- | --- | --- |
| `DataType` | `core/core_typedef.h` | `kUnk/kInt/kFloat/kString/kBytes/kImage/kBool`（`kUnk=0` 非法/未赋值） |
| `PinDirection` | 同上 | `kIn/kOut`；属性不是引脚，不在此枚举内 |
| `PinKey` | 同上 | `std::string` |
| `WkId` / `kNullId` | 同上 | 工作 ID 类型与空值 |
| `ByteBuffer` / `String` | `basic/basic_typedef.h` | 字节向量 / 字符串 |
| `ImageData` / `ImageHandle` | `basic/image_data.h` | 借用图像描述（packed）/ 自持有像素所有权的图像句柄 |
| `ToString` / `ToInt32` / `ToWide` / `NewUid` | `basic/str_util.h` | 数值解析、编码转换、ASCII 大小写、UID |
| `Timestamp` / `TimeTracker` | `basic/time_util.h` | 原子计数 / 计时器 |
| `IdSeed<T>` | `basic/id_seed.hpp` | ID 生成器（非线程安全） |
| `DirectedGraph<V,A,K>` | `core/directed_graph.hpp` | 有向图，支持判环 |
| `AGV_LOG_*` 宏 / `GetLogger()` | `basic/log_service.h` | 统一日志门面 |
| `DynamicLibraryLoader` | `system/dynamic_library_loader.h` | 跨平台动态库加载 |

## 绘制图元与序列化代理（`namespace agv`，graphics）

### 绘制图元

| 类型 | 头文件 | 用途 |
| --- | --- | --- |
| `Point2D<T>`（`Point2`/`Point2f`） | `graphics/point2.hpp` | 二维点 + 向量运算 |
| `Point3D<T>`（`Point3`/`Point3f`） | `graphics/point3.hpp` | 三维点 + 向量运算 |
| `Line<PointType>` | `graphics/line.hpp` | 线段 |
| `Rect<T>` | `graphics/rect.hpp` | 旋转矩形 |
| `Circle<T>` | `graphics/circle.hpp` | 圆 |
| `PointSet<PointType>` | `graphics/point_set.hpp` | 点集/多边形顶点 |
| `Text` | `graphics/text.h` | 文本图元 |
| `Roi<T>` | `graphics/roi.hpp` | 矩形/多边形区域 |
| `Color` | `graphics/color.h` | RGBA 颜色 |

### 序列化代理

| 类型 | 头文件 | 用途 |
| --- | --- | --- |
| （字符串） | `basic/portable_stream.h` | `detail::WriteString/ReadString`，`[len][utf8]` |
| `ArrayX<T,N>` | `graphics/array_x.hpp` | 定长数组 |
| `VecProxy<E,Ref>` | `graphics/vec_proxy.hpp` | `[count][元素流]` |
| `DictProxy<K,V,Ref>` | `graphics/dict_proxy.hpp` | map 序列化 |
| `ProxyCombine<A,B,Ref>` | `graphics/proxy_combine.hpp` | 顺序拼接 |
| `ElementProxy<T,Ref>` | `graphics/element_proxy.hpp` | 标量包装 |
| `DefaultCreator<T>` | `graphics/default_creator.hpp` | 反序列化元素创建 |

## 常用模式片段

```cpp
// 创建工程根过程与独立引擎
agv::core::Process project("project");
auto* flow = project.appendChild(std::make_shared<agv::core::Process>(uid));
agv::core::Engine engine(3);

// 创建工具并挂到过程（工厂）
auto tool = factory.createTool(clsId, uid);
process->appendTool(tool);

// 设置工具属性（属性由工具自身声明；未声明时返回 false）
tool->setPropertyString("ImagePath", "ImageCalib.bmp");

// 连接 Pin：下游 SinkPin 绑定上游 SourcePin；传 nullptr 断开
tool->connect("in", upstreamSourcePin);
tool->connect("in", nullptr);

// 异步提交与等待
auto wid = engine.commit(process, [](agv::core::WkId id){ /* done */ });
auto result = engine.wait(wid, std::chrono::milliseconds(2000));
```
