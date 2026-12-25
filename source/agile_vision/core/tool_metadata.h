/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: tool_metadata.h
 *   Copyright (c) 2024-2024 scofieldzhu
 *
 *   MIT License
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */
#ifndef __agile_vision_core_tool_metadata_h__
#define __agile_vision_core_tool_metadata_h__

#include <cstdint>
#include <string>
#include <vector>
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/data_spec.h"

namespace agv::core {

    /// @brief Tool 的类布局版本（vtable + 成员布局 + Pin/Property 对象布局）。
    /// 任何会让既有插件二进制不兼容的改动都必须 +1；宿主要求插件精确匹配。
    /// v6：Tool 不再持有 ProcessManager（子图移到 Process），去掉 child_process_manager_。
    /// v7：DataBuffer 增加图像 owner 表，SourcePin/SinkPin 内嵌的 DataBuffer 布局随之变化。
    /// v8：ImageData 增加 plane_count/planes[3]，多平面（YUV420P 等）随插件 ABI 变化。
    /// v9：ImageData 移除 type/channel/bits/size/stride/data，统一为 pixel_format + planes[]。
    /// v10：宿主 Process/Engine 布局调整（预留工作号、引擎唯一 id 等），并移除 Tool::clone 虚函数；插件需按当前 SDK 重编。
    /// v11：PinDesc/PinDecl/PinMetadata 移除 deprecated，PinMetaC 同步移除该字段。
    /// v12：DataSpec 移除 subtype 并把 DataSpec::major_type 重命名为 data_type；属性增加显式 editor_hint。
    /// v13：PinDesc 拆解，spec/alias/owner 下放到 SinkPin 与 SourcePin。
    constexpr int32_t kToolLayoutVersion = 13;
    /// @brief 插件 ABI 主版本：1 旧三函数；2 版本协商与 Pin 清单；3 属性清单；4 属性默认值；
    /// 5 移除 deprecated 字段；6 移除 subtype 并以 editor_hint 显式表达属性编辑器提示。
    constexpr int kToolAbiV1 = 1;
    constexpr int kToolAbiV2 = 2;
    constexpr int kToolAbiV3 = 3;
    constexpr int kToolAbiV4 = 4;
    constexpr int kToolAbiV5 = 5;
    constexpr int kToolAbiV6 = 6;
    constexpr int kToolAbiCurrent = kToolAbiV6;
    constexpr uint32_t kToolMetaMaxPins = 256;
    constexpr uint32_t kToolMetaMaxProperties = 256;

    /// @brief 一个 Pin 的 C ABI 描述：纯 POD，字符串指针由插件持有，调用方需立即拷贝。
    struct PinMetaC
    {
        const char* key = nullptr;
        int32_t pin_type = 0;
        int32_t data_type = 0;
        uint32_t array_size = 0;
        const char* alias = nullptr;
        int32_t optional = 0;
    };

    /// @brief v3 新增：一个属性的 C ABI 描述：纯 POD，字符串指针由插件持有。
    struct PropertyMetaC
    {
        const char* key = nullptr;
        int32_t data_type = 0;
        int32_t editor_hint = 0;
        uint32_t array_size = 0;
        const char* alias = nullptr;
    };

    /// @brief 一个工具的 C ABI 元数据；pins/properties 数组由插件持有，长度受上限约束。
    /// 追加字段均按 abi_version 做保护，宿主不会越界读取低版本插件的结构体。
    struct ToolMetaC
    {
        int32_t abi_version = kToolAbiV1;
        const char* clsid = nullptr;
        const char* name = nullptr;
        uint32_t pin_count = 0;
        const PinMetaC* pins = nullptr;
        uint32_t property_count = 0;
        const PropertyMetaC* properties = nullptr;
        /// @brief v4 追加：与 properties 等长的默认值文本数组，可为空指针表示不提供。
        /// 之所以用并列数组而不扩展 PropertyMetaC，是为了不改变该数组的步长、保住 v3 布局。
        const char* const* property_defaults = nullptr;
    };

    /// @brief C++ 侧值语义 Pin 元数据，供 UI 自动生成配置界面使用。
    struct PinMetadata
    {
        std::string key;
        PinDirection direction = PinDirection::kIn;
        DataType data_type = DataType::kUnk;
        unsigned int array_size = 1;
        std::string alias;
        bool optional = false;
    };

    /// @brief C++ 侧值语义属性元数据；属性不属于引脚，单独成表。
    struct PropertyMetadata
    {
        std::string key;
        DataType data_type = DataType::kUnk;
        unsigned int array_size = 1;
        std::string alias;
        PropertyEditorHint editor_hint = PropertyEditorHint::kDefault;
        /// @brief 默认值的展示文本；C ABI 尚无该字段，插件静态元数据里为空。
        std::string default_text;
    };

    /// @brief C++ 侧值语义工具元数据。
    struct ToolMetadata
    {
        int abi_version = kToolAbiV1;
        std::string clsid;
        std::string name;
        std::vector<PinMetadata> pins;
        std::vector<PropertyMetadata> properties;
    };

    /// @brief 插件 DLL 可选导出：int32_t GetToolABIVersion(void)。缺失时视为 v1。
    using GetToolAbiVersionFunc = int32_t(*)();
    /// @brief 插件 DLL 可选导出（v2 必需）：const ToolMetaC* GetToolMeta(void)。
    using GetToolMetaFunc = const ToolMetaC*(*)();

    /// @brief 判断宿主是否支持插件声明的 ABI 版本。
    AGV_CORE_API bool IsToolAbiVersionSupported(int version);
    /// @brief 将 C ABI 元数据立即拷贝为值语义结构；畸形输入返回 false。
    AGV_CORE_API bool CopyToolMetadata(const ToolMetaC* c_meta, ToolMetadata* out);

}

#endif
