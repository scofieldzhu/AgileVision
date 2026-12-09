/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: plugin_entry.cpp
 *   Copyright (c) 2026 scofieldzhu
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
#include "loop_process_tool.h"
#include "loop_process_tool_export.h"
#include "agile_vision/core/tool_metadata.h"

namespace {

    constexpr int32_t kInDirection = static_cast<int32_t>(agv::core::PinDirection::kIn);
    constexpr int32_t kOutDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);
    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kFloatType = static_cast<int32_t>(agv::core::DataType::kFloat);
    constexpr int32_t kStringType = static_cast<int32_t>(agv::core::DataType::kString);

    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "WhileCondition", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "While condition", .optional = 1},
        {.key = "IterationIndex", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Iteration index"}
    };

    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "MaxIterations", .data_type = kIntType, .array_size = 1, .alias = "Max iterations"},
        {.key = "ProcessIID", .data_type = kStringType, .array_size = 1, .alias = "Child process iid"}
    };

    // 与 properties 等长的默认值文本（v4）；空串表示该属性未声明默认值。
    const char* const kPluginDefaults[] = {"100", ""};

    // 元数据由插件持有并保持静态；宿主会立即拷贝为值语义结构。
    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::toolbox::loop_process::kClsId,
        .name = agv::toolbox::loop_process::kDisplayName,
        .pin_count = 3,
        .pins = kPluginPins,
        .property_count = 2,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}

AGV_EXTERN_C_BEGIN
    AGV_LOOP_PROCESS_TOOL_API const char* GetToolClsID(void)
    {
        return agv::toolbox::loop_process::kClsId;
    }

    AGV_LOOP_PROCESS_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid)
    {
        return new agv::toolbox::loop_process::LoopProcessTool(iid != nullptr ? iid : "");
    }

    AGV_LOOP_PROCESS_TOOL_API void DestroyToolInstance(agv::core::Tool* tool)
    {
        delete tool;
    }

    AGV_LOOP_PROCESS_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

    AGV_LOOP_PROCESS_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return agv::core::kToolLayoutVersion;
    }

    AGV_LOOP_PROCESS_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
AGV_EXTERN_C_END
