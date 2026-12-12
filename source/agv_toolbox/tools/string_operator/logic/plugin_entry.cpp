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
#include "string_operator_tool.h"
#include "string_operator_tool_export.h"
#include "agile_vision/core/tool_metadata.h"

namespace {

    constexpr int32_t kInDirection = static_cast<int32_t>(agv::core::PinDirection::kIn);
    constexpr int32_t kOutDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);
    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kStringType = static_cast<int32_t>(agv::core::DataType::kString);
    constexpr int32_t kBoolType = static_cast<int32_t>(agv::core::DataType::kBool);

    // 与 StringOperatorTool 构造期声明保持同步：Status 由 Tool 基类自动添加。
    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "InputString", .pin_type = kInDirection, .data_type = kStringType, .array_size = 1, .alias = "Input string", .optional = 1},
        {.key = "Result", .pin_type = kOutDirection, .data_type = kStringType, .array_size = 1, .alias = "Result"},
        {.key = "Success", .pin_type = kOutDirection, .data_type = kBoolType, .array_size = 1, .alias = "Success"},
        {.key = "ErrorMessage", .pin_type = kOutDirection, .data_type = kStringType, .array_size = 1, .alias = "Error message"}
    };

    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "Operation", .data_type = kStringType, .array_size = 1, .alias = "Operation"},
        {.key = "ManualInput", .data_type = kStringType, .array_size = 1, .alias = "Manual input"},
        {.key = "UseUpstream", .data_type = kBoolType, .array_size = 1, .alias = "Use upstream input"},
        {.key = "StartIndex", .data_type = kIntType, .array_size = 1, .alias = "Start index"},
        {.key = "Length", .data_type = kIntType, .array_size = 1, .alias = "Length"},
        {.key = "Delimiter", .data_type = kStringType, .array_size = 1, .alias = "Delimiter"},
        {.key = "SegmentIndex", .data_type = kIntType, .array_size = 1, .alias = "Segment index"},
        {.key = "FindText", .data_type = kStringType, .array_size = 1, .alias = "Find text"},
        {.key = "ReplaceText", .data_type = kStringType, .array_size = 1, .alias = "Replace text"},
        {.key = "AppendText", .data_type = kStringType, .array_size = 1, .alias = "Append text"},
        {.key = "CaseTarget", .data_type = kIntType, .array_size = 1, .alias = "Case target"},
        {.key = "ui.x", .data_type = kIntType, .array_size = 1, .alias = "Canvas X"},
        {.key = "ui.y", .data_type = kIntType, .array_size = 1, .alias = "Canvas Y"},
        {.key = "ui.title", .data_type = kStringType, .array_size = 1, .alias = "Canvas Title"}
    };

    // 与 properties 等长的默认值文本（v4）；空串表示默认值为空字符串。
    const char* const kPluginDefaults[] = {"trim", "", "0", "0", "0", "", "1", "", "", "", "1", "0", "0", ""};

    // 元数据由插件持有并保持静态；宿主会立即拷贝为值语义结构。
    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::toolbox::string_operator::kClsId,
        .name = agv::toolbox::string_operator::kDisplayName,
        .pin_count = 5,
        .pins = kPluginPins,
        .property_count = 14,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}

AGV_EXTERN_C_BEGIN
    AGV_STRING_OPERATOR_TOOL_API const char* GetToolClsID(void)
    {
        return agv::toolbox::string_operator::kClsId;
    }

    AGV_STRING_OPERATOR_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid)
    {
        return new agv::toolbox::string_operator::StringOperatorTool(iid != nullptr ? iid : "");
    }

    AGV_STRING_OPERATOR_TOOL_API void DestroyToolInstance(agv::core::Tool* tool)
    {
        delete tool;
    }

    AGV_STRING_OPERATOR_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

    AGV_STRING_OPERATOR_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return agv::core::kToolLayoutVersion;
    }

    AGV_STRING_OPERATOR_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
AGV_EXTERN_C_END
