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

#include "logic_operator_tool.h"
#include "logic_operator_tool_export.h"
#include "agile_vision/core/tool_meta.h"

namespace {

    constexpr int32_t kInDirection = static_cast<int32_t>(agv::core::PinDirection::kIn);
    constexpr int32_t kOutDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);
    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kStringType = static_cast<int32_t>(agv::core::DataType::kString);
    constexpr int32_t kBoolType = static_cast<int32_t>(agv::core::DataType::kBool);

    // 与 LogicOperatorTool 构造期声明保持同步：Status 由 Tool 基类自动添加；DataN/ValueN 为每行可选输入。
    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "Data1", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 1", .optional = 1},
        {.key = "Data2", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 2", .optional = 1},
        {.key = "Data3", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 3", .optional = 1},
        {.key = "Data4", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 4", .optional = 1},
        {.key = "Data5", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 5", .optional = 1},
        {.key = "Data6", .pin_type = kInDirection, .data_type = kBoolType, .array_size = 1, .alias = "Data 6", .optional = 1},
        {.key = "Value1", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 1", .optional = 1},
        {.key = "Value2", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 2", .optional = 1},
        {.key = "Value3", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 3", .optional = 1},
        {.key = "Value4", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 4", .optional = 1},
        {.key = "Value5", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 5", .optional = 1},
        {.key = "Value6", .pin_type = kInDirection, .data_type = kIntType, .array_size = 1, .alias = "Value 6", .optional = 1},
        {.key = "Result", .pin_type = kOutDirection, .data_type = kBoolType, .array_size = 1, .alias = "Result"},
        {.key = "ResultString", .pin_type = kOutDirection, .data_type = kStringType, .array_size = 1, .alias = "Result string"},
        {.key = "ModuleStatus", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Module status"}
    };

    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "Operation", .data_type = kStringType, .array_size = 1, .alias = "Operation"},
        {.key = "DataCount", .data_type = kIntType, .array_size = 1, .alias = "Data count"},
        {.key = "Continuous", .data_type = kBoolType, .array_size = 1, .alias = "Continuous execution"},
        {.key = "ui.x", .data_type = kIntType, .array_size = 1, .alias = "Canvas X"},
        {.key = "ui.y", .data_type = kIntType, .array_size = 1, .alias = "Canvas Y"},
        {.key = "ui.title", .data_type = kStringType, .array_size = 1, .alias = "Canvas Title"}
    };

    // 与 properties 等长的默认值文本（v4）；空串表示默认值为空字符串。
    const char* const kPluginDefaults[] = {"AND", "3", "0", "0", "0", ""};

    // 元数据由插件持有并保持静态；宿主会立即拷贝为值语义结构。
    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::toolbox::logic_operator::kClsId,
        .name = agv::toolbox::logic_operator::kDisplayName,
        .pin_count = 16,
        .pins = kPluginPins,
        .property_count = 6,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}

AGV_EXTERN_C_BEGIN
    AGV_LOGIC_OPERATOR_TOOL_API const char* GetToolClsID(void)
    {
        return agv::toolbox::logic_operator::kClsId;
    }

    AGV_LOGIC_OPERATOR_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid)
    {
        return new agv::toolbox::logic_operator::LogicOperatorTool(iid != nullptr ? iid : "");
    }

    AGV_LOGIC_OPERATOR_TOOL_API void DestroyToolInstance(agv::core::Tool* tool)
    {
        delete tool;
    }

    AGV_LOGIC_OPERATOR_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

    AGV_LOGIC_OPERATOR_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return agv::core::kToolLayoutVersion;
    }

    AGV_LOGIC_OPERATOR_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
AGV_EXTERN_C_END
