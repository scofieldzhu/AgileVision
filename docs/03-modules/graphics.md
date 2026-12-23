# graphics 模块

绘制图元 + 二进制序列化框架。全部为头文件（`.h/.hpp`），无独立构建目标，随 basic 模块安装，命名空间 `agv`。

## 文件与职责

| 文件 | 核心类型 | 职责 |
| --- | --- | --- |
| `graphics_typedef.h` | — | 兼容聚合头，包含 point2.hpp / point3.hpp |
| `point2.hpp` | `Point2D<T>`，别名 `Point2/Point2f` | 二维点：`x/y` 值语义 + 向量运算（`+ - - dot cross length distance`） |
| `point3.hpp` | `Point3D<T>`，别名 `Point3/Point3f` | 三维点：`x/y/z` 值语义 + 向量运算 |
| `line.hpp` | `Line<PointType>`，别名 `Line2/Line2f/Line3/Line3f` | 线段：两端点 + `length()` |
| `rect.hpp` | `Rect<T>` | 旋转矩形：左上角/尺寸/角度 + `width/height/area/contains` |
| `circle.hpp` | `Circle<T>` | 圆：圆心/半径 + `area/circumference/contains` |
| `point_set.hpp` | `PointSet<PointType>`，别名 `PointSet2/2f/3/3f` | 有序点集/折线/多边形顶点 + `bounds()` |
| `text.h` | `Text` | 文本图元：内容/位置/颜色/字号 |
| `roi.hpp` | `Roi<T>`，别名 `Roi2/2f` | 区域：矩形或多边形（`Kind{kRect,kPolygon}`）+ `bounds/contains` |
| `color.h` | `Color` + 命名色 `kWhite/...` | RGBA 颜色，带独立 `COLR` 帧 |
| `array_x.hpp` | `ArrayX<T,S>` | 定长数组（`operator[]` 越界断言，不抛异常） |
| `graphics.h` | — | 总聚合头，include 全部代理与图元 |
| `graphics_export.h` | `AGV_GRAPHICS_API` | 导出宏 |

### 序列化代理

| 文件 | 核心类型 | 职责 |
| --- | --- | --- |
| `is_serializable.hpp` | concept `IsSerializable`、`VecMemberSerializable` | 序列化能力的编译期契约 |
| `default_creator.hpp` | `DefaultCreator<T>` | 反序列化时创建元素（仅值类型，无指针特化） |
| `element_proxy.hpp` | `ElementProxy<T, Ref>` | 包装单个标量（算术类型且 ≥4 字节） |
| `vec_proxy.hpp` | `VecProxy<E, Ref>` | 拥有/引用 `std::vector<E>` 的序列化 |
| `dict_proxy.hpp` | `DictProxy<K,V,Ref>` | 拥有/引用 `std::map<K,V>` 的序列化 |
| `proxy_combine.hpp` | `ProxyCombine<A,B,Ref>` | 两个可序列化代理的顺序拼接 |

## 绘制图元

所有图元都提供 `serializeToBytes()/loadBytes()`，可直接走二进制协议；`Color` 也带独立 `COLR` 帧。

- `Point2D<T>` / `Point3D<T>`：`T x{}; T y{};`（三维多 `z`），值类型（聚合初始化 `Point2{1, 2}` 可用），提供 `dot/cross/length/distance` 与 `operator==`。
- `Line<PointType>`：`p1()/p2()` 端点为 `Point2D`，`length()` 返回欧氏长度。
- `Rect<T>`：`lt()/size()/angle()`；`width()/height()/area()`；`contains(pt)` 绕左上角反向旋转后做轴对齐判断（角度制）。
- `Circle<T>`：`center()/radius()`；`area()/circumference()`；`contains(pt)`。
- `PointSet<PointType>`：`add()/operator[]/points()/bounds()`，序列化复用 `VECP` 帧。
- `Text`：`content/position/color/font_size`，`TEXT` 帧。
- `Roi<T>`：矩形或多边形区域，`contains()` 对矩形走 `Rect::contains`、对多边形走射线法；`ROIM` 帧。

## 序列化代理机制

核心思想：存储与序列化职责分离。`bool Ref` 参数切换两种特化：

- `Ref=false`：拥有数据，实现完整 `serializeToBytes/loadBytes`。
- `Ref=true`：持有成员引用，静态 `SerializeToBytes/LoadBytes` 委托给 `Ref=false` 实现，用于把成员直接绑定进协议。

### VecProxy<E, Ref>

- 算术元素：`[uint32 数量][连续原始字节]`。
- `std::string` 元素：逐个 `detail::WriteString` 编码（`STRP` 帧，不构造临时对象）；读取用 `detail::ReadString`。
- 可序列化对象：逐个 `serializeToBytes` 拼接；加载用 `DefaultCreator<E>::Create()` 创建后 `loadBytes` 回填。
- 提供成对的 `mutableData()/data()`。

### DictProxy<K,V,Ref>

- `K` 限算术或 `string`，`V` 需满足 `VecProxyMember`。
- 序列化：拆成 keys/values 两个 `VecProxy` 字节流，头部 `[uint32 数量][uint32 keys 字节数]`。
- 反序列化：先恢复两个向量，再按下标 `insert` 重组（依赖 `std::map` 有序）。

### ProxyCombine<A,B,Ref>

- `Ref=false`：拥有 A、B 两个代理。
- `Ref=true`：持有 `A&`、`B&`，是 `Line`、`Circle` 直接绑定成员的关键。
- `SerializeToBytes` 拼接两流；`LoadBytes` 依次加载并返回总消费字节数。

## 使用方式

- GUI 侧用图元描述叠加内容（ROI/文本/点集），渲染由 `agv_studio` 的适配层完成，图元本身不依赖 Qt。
- core 的持久化复用底层代理：`DataSpec` 用 `ArrayX<unsigned int,3>` 打包字段，`DataBuffer` 用 `VecProxy`，`GlobalVariable` 用 `ElementProxy`。详见 [序列化体系](../02-architecture/serialization.md)。

> 注：本模块原名为 `geometry`，现已更名为 `graphics`；`VecProxy<E*>` 指针路径与 `DefaultCreator<T*>` 已删除（无调用方），`ArrayX::operator[]` 越界改为断言而非抛异常。
