/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: plugin_entry.cpp
 *   Copyright (c) 2023-2024 scofieldzhu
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
 
#include "constant_int_tool.h"
#include "sample_tool_export.h"
#include <stdexcept>

/// @brief 插件 C ABI 入口与静态元数据。
/// 宿主按符号名解析：GetToolClsID / CreateToolInstance / DestroyToolInstance，
/// 以及 v2 起的 GetToolABIVersion / GetToolMeta（v3 的元数据额外带属性数组）。

#ifndef AGV_SAMPLE_TOOL_NO_STATIC_METADATA
namespace {

    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kOutputDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);

    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutputDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "Out", .pin_type = kOutputDirection, .data_type = kIntType, .array_size = 1, .alias = "Value"}
    };

    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "Value", .data_type = kIntType, .array_size = 1, .alias = "Constant value"}
    };

    // 与 properties 等长的默认值文本（v4）；顺序必须与 kPluginProperties 一致。
    const char* const kPluginDefaults[] = {"7"};

    // 元数据由插件持有并保持静态；宿主会立即拷贝为值语义结构。
    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::sample::ConstantIntTool::kClsId,
        .name = "Constant Int Tool",
        .pin_count = 2,
        .pins = kPluginPins,
        .property_count = 1,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}
#endif

AGV_EXTERN_C_BEGIN
#if defined(AGV_SAMPLE_TOOL_EMPTY_CLSID)
    AGV_SAMPLE_TOOL_API const char* GetToolClsID(void) noexcept(false)
    {
        return "";
    }
#elif defined(AGV_SAMPLE_TOOL_THROW_CLSID)
    AGV_SAMPLE_TOOL_API const char* GetToolClsID(void) noexcept(false)
    {
        throw std::runtime_error("fixture entry failure");
    }
#else
    AGV_SAMPLE_TOOL_API const char* GetToolClsID(void) noexcept(false)
    {
        return agv::sample::ConstantIntTool::kClsId;
    }
#endif

    AGV_SAMPLE_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid) noexcept(false)
    {
#if defined(AGV_SAMPLE_TOOL_THROW_CREATE)
        (void)iid;
        throw 42;
#elif defined(AGV_SAMPLE_TOOL_NULL_CREATE)
        (void)iid;
        return nullptr;
#else
        // 插件 ABI 要求由插件分配、由 DestroyToolInstance 释放，故此处使用裸 new（规范中的工厂例外）。
        return new agv::sample::ConstantIntTool(iid != nullptr ? iid : "");
#endif
    }

    AGV_SAMPLE_TOOL_API void DestroyToolInstance(agv::core::Tool* tool) noexcept(false)
    {
        delete tool;
#if defined(AGV_SAMPLE_TOOL_THROW_DESTROY)
        throw 42;
#endif
    }

    AGV_SAMPLE_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

#ifndef AGV_SAMPLE_TOOL_LEGACY
    // 布局版本是必导出符号；未导出说明插件按旧 SDK 编译，宿主会拒绝加载。
    AGV_SAMPLE_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return agv::core::kToolLayoutVersion;
    }
#endif

#ifndef AGV_SAMPLE_TOOL_NO_STATIC_METADATA
    AGV_SAMPLE_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
#endif
AGV_EXTERN_C_END
