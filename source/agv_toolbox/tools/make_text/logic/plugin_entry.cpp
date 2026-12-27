/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: plugin_entry.cpp
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#include "make_text_tool.h"
#include "make_text_tool_export.h"
#include "agile_vision/core/tool_meta.h"

namespace {

    constexpr int32_t kOutDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);
    constexpr int32_t kBoolType = static_cast<int32_t>(agv::core::DataType::kBool);
    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kStringType = static_cast<int32_t>(agv::core::DataType::kString);

    // 与 MakeTextTool 构造期声明保持同步：不声明任何 SinkPin，只有 Status 与 Text 两个输出。
    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "Text", .pin_type = kOutDirection, .data_type = kStringType, .array_size = 1, .alias = "Generated text"}
    };

    // 数据行（编号、数据链接、格式）以三张等长动态数组属性存储，运行时按引用解析上游 SourcePin。
    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "FormatText", .data_type = kStringType, .array_size = 1, .alias = "Format text"},
        {.key = "WriteLog", .data_type = kBoolType, .array_size = 1, .alias = "Write log"},
        {.key = "RowIndexes", .data_type = kIntType, .array_size = 0, .alias = "Row indexes"},
        {.key = "RowData", .data_type = kStringType, .array_size = 0, .alias = "Row data links"},
        {.key = "RowFormats", .data_type = kStringType, .array_size = 0, .alias = "Row formats"},
        {.key = "ui.x", .data_type = kIntType, .array_size = 1, .alias = "Canvas X"},
        {.key = "ui.y", .data_type = kIntType, .array_size = 1, .alias = "Canvas Y"},
        {.key = "ui.title", .data_type = kStringType, .array_size = 1, .alias = "Canvas Title"}
    };

    // 与 properties 等长的默认值文本（v4）；空串表示该属性未声明默认值或为动态数组。
    const char* const kPluginDefaults[] = {
        "X=%d, Y=%d, Angle=%.2f", "0", "", "", "", "0", "0", ""
    };

    // 元数据由插件持有并保持静态；宿主会立即拷贝为值语义结构。
    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::toolbox::make_text::kClsId,
        .name = agv::toolbox::make_text::kDisplayName,
        .pin_count = 2,
        .pins = kPluginPins,
        .property_count = 8,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}

AGV_EXTERN_C_BEGIN
    AGV_MAKE_TEXT_TOOL_API const char* GetToolClsID(void)
    {
        return agv::toolbox::make_text::kClsId;
    }

    AGV_MAKE_TEXT_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid)
    {
        return new agv::toolbox::make_text::MakeTextTool(iid != nullptr ? iid : "");
    }

    AGV_MAKE_TEXT_TOOL_API void DestroyToolInstance(agv::core::Tool* tool)
    {
        delete tool;
    }

    AGV_MAKE_TEXT_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

    AGV_MAKE_TEXT_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolLayoutVersion);
    }

    AGV_MAKE_TEXT_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
AGV_EXTERN_C_END
