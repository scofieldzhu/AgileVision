# 数据类型模型设计决策（DataType）

> 本文件固化 `agv::core::DataType` 的取舍结论，作为后续实现的依据。结论以当前源码为准，落地后需与代码同步。
> 相关源码：`core/core_typedef.h`、`core/data_spec.h`、`core/data_buffer.h/.cpp`、`core/tool_property.h`、`core/tool_metadata.h`、`package/common.proto`。

## 1. 背景

当前 `DataType`（`core_typedef.h`）为：

```
kUnk, kInt, kFloat, kString, kBytes, kImage, kBool
```

`DataSpec` 曾带一个 `unsigned int subtype` 字段（已移除）：围绕「是否够通用、是否冗余、是否需要新增」的评审形成以下决策；第 83 组删除该字段后，`DataSpec` 仅保留 `data_type` 与 `arry_size`。

## 2. 决策总览

| 编号 | 决策 | 说明 |
| --- | --- | --- |
| D1 | **不新增 `kDouble`** | 视觉测量/标定/3D 的数值范围下 `float`(32bit) 精度足够 |
| D2 | **图像格式只归 `ImageData`** | 图像格式（位深/通道/伪彩色/容器）应归属 `ImageData` |
| D3 | **新增 `kBool`** | 补 PASS/FAIL、条件判定引脚的语义空白 |
| D4 | **保留 `kUnk` 哨兵**（实施后回退） | `kUnk=0` 作为「未初始化/非法」哨兵；不提供 `kInvalidDataType` 辅助 |
| D5 | **已移除 `subtype`** | `DataSpec` 只保留 `data_type`/`arry_size`；属性编辑器提示改由 `PropertyEditorHint` 表达 |

最终枚举：

```
kUnk = 0, kInt = 1, kFloat = 2, kString = 3, kBytes = 4, kImage = 5, kBool = 6
```

数值 0 的具名成员为 `kUnk`，表示「非法/未赋值」哨兵；其余枚举值保持既有数值映射。

## 3. 各决策理由

### D1 不引入 `kDouble`

视觉测量、相机标定、3D 重建的数值量级与精度要求下，`float` 约 7 位有效数字已足够；实测项目极少需要双精度。长链路浮点累积误差、超大世界坐标属于**算法内部**用 `double` 中间量解决的问题，不应让 pin 类型体系背负一个几乎不用的类型。

### D2 `DataSpec` 不表达图像格式

历史方案曾考虑用 `DataSpec.subtype` 补图像格式，有四个结构性缺陷：

1. **像素格式是多维属性**（元素类型 × 通道数 × 位深 × 通道顺序 × 色彩模型 × 调色板），单个 `uint32` 装不下，硬塞只会变成「魔法数字」。
2. **两个真相源**：`ImageData` 已有 `pixel_format` 与 `planes[]`（每平面 stride/size），再在 DataSpec 冗余一份，必然漂移。
3. **语义错位**：旧 `subtype` 仍参与 `compatibleWith()` 的同类型判定；一旦表达像素格式，就把「连接只判断是不是图像」和「运行时具体格式」耦合死。
4. **容器与像素正交**：BMP/PNG/JPEG 是文件容器/编码，不是像素排布，混入同一字段会搅乱两层概念。

**图像格式的正确归属**：

- 像素格式放在 `ImageData`（`pixel_format` 表达元素类型/通道/位深，`planes` 表达平面布局），已覆盖 24 位 RGB、32 位 BGRA 等常规格式。
- 伪彩色/索引色若确有需求，应给 `ImageData` 增加 `kind`(direct/indexed) + palette 指针/长度，而不是放进 `DataSpec`。
- 容器/编码字节流（BMP/PNG/JPEG 文件）本质是 `kBytes`，不塞 `kImage`。

### D3 新增 `kBool`

视觉流程中大量存在布尔语义：PASS/FAIL、OK/NG、条件判定、开关。当前只能用 `kInt` 0/1 退化表达，丢失类型语义、连接校验退化为「是 int 就能连」。新增 `kBool` 成本低（`fundamental_bytes_` 按 1 字节存储），收益明确。

### D4 保留 `kUnk` 哨兵（实施后回退）

最初方案评估把 `kUnk` 仅当作未初始化哨兵，计划移除其枚举名并由数值 0 承担非法位；该方案实施后又按当前源码回退为 `kUnk` 具名形式。**当前结论以回退后的源码为准：保留 `kUnk` 枚举成员，不再引入 `kInvalidDataType` / `IsValidDataType()` 辅助。**

当前处理方式：

- `enum class DataType` 保持 `kUnk` 为首个成员（值为 0），后续 `kInt=1..kBool=6` 的数值映射不变；
- `DataSpec::data_type`、`PropertyValue::type`、`PinMetadata/PropertyMetadata::data_type` 的默认值与判空统一使用 `DataType::kUnk`；
- `DataSpec::compatibleWith()` 拒绝任一方为 `kUnk` 的规格；`arry_size==0`（动态数组）在兼容判定中作为长度通配，定长数组仍要求长度相等；`declareSinkPins/declareSourcePins` 也拒绝把 `kUnk` 声明为 pin 类型；
- `kUnk` 是未赋值/非法哨兵，不承载运行时数据；其数值 0 与既有帧/协议语义保持一致。

### D5 移除 `subtype`

原结论是冻结该字段、约定必须为 0；但实现中它又被当作属性面板的 UI 编辑器提示（1=文件夹选择、2=后缀多选），和“保留字段”的约定冲突。第 83 组完成删除：`DataSpec` 序列化改为 `Arry2u`（`data_type` + `arry_size`），并把 UI 提示迁移到显式的 `PropertyEditorHint`（`PropertyDesc` / `PropertyMetadata` / `PropertyMetaC.editor_hint`）。Pin/属性元数据里的 subtype 同步删除；DataSpec 的 `major_type` 重命名为 `data_type`。

## 4. 兼容性

- **数值映射**：`kUnk=0`、`kInt..kImage=1..5`、`kBool=6`；0 仍表示「未赋值/非法」，因此既有帧与 `pbDataType` 的 0..5 语义不变。
- **帧/ABI**：`DataType` 的 `uint32` 序列化形态不变；`PinMetaC/PropertyMetaC` 的 `data_type` 为 int32，新增值 6 不改变布局，无需升 ABI/帧版本。
- **Protobuf**：`common.proto` 增加 `PB_DT_BOOL = 6`。
- **源码级**：默认值/判空使用 `DataType::kUnk`；不再提供 `kInvalidDataType` / `IsValidDataType()` 等公开辅助，内部基础类型判定由实现按枚举值分派。

## 5. 后续（不在本次范围）

- `ImageData` 的伪彩色/索引色 palette 扩展。
- `kInt64/kUInt`：仅当时间戳/大计数确有需求再议。
- `GlobalVariable::DataType`（`DT_BOOLEAN/DT_INT/DT_FLOAT/DT_STRING`）与主 `DataType` 的合并或废弃，单独评估。
