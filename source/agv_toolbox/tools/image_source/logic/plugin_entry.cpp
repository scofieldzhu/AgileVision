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
#include "image_source_tool.h"
#include "image_source_tool_export.h"
#include "agile_vision/core/tool_metadata.h"

namespace {

    constexpr int32_t kOutDirection = static_cast<int32_t>(agv::core::PinDirection::kOut);
    constexpr int32_t kIntType = static_cast<int32_t>(agv::core::DataType::kInt);
    constexpr int32_t kStringType = static_cast<int32_t>(agv::core::DataType::kString);
    constexpr int32_t kImageType = static_cast<int32_t>(agv::core::DataType::kImage);

    const agv::core::PinMetaC kPluginPins[] = {
        {.key = "Status", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Status"},
        {.key = "Image", .pin_type = kOutDirection, .data_type = kImageType, .array_size = 1, .alias = "Image"},
        {.key = "TotalCount", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Total count"},
        {.key = "CurrentFileName", .pin_type = kOutDirection, .data_type = kStringType, .array_size = 1, .alias = "Current file name"},
        {.key = "CurrentIndex", .pin_type = kOutDirection, .data_type = kIntType, .array_size = 1, .alias = "Current index"}
    };

    const agv::core::PropertyMetaC kPluginProperties[] = {
        {.key = "Folder", .data_type = kStringType,
            .editor_hint = static_cast<int32_t>(agv::core::PropertyEditorHint::kFolderPicker), .array_size = 1, .alias = "Image folder"},
        {.key = "Format", .data_type = kStringType,
            .editor_hint = static_cast<int32_t>(agv::core::PropertyEditorHint::kExtensionMultiSelect), .array_size = 1, .alias = "File format"},
        {.key = "ui.x", .data_type = kIntType, .array_size = 1, .alias = "Canvas X"},
        {.key = "ui.y", .data_type = kIntType, .array_size = 1, .alias = "Canvas Y"},
        {.key = "ui.title", .data_type = kStringType, .array_size = 1, .alias = "Canvas Title"}
    };

    const char* const kPluginDefaults[] = {"", "*.png;*.jpg;*.jpeg;*.bmp", "0", "0", ""};

    const agv::core::ToolMetaC kPluginMeta = {
        .abi_version = agv::core::kToolAbiCurrent,
        .clsid = agv::toolbox::image_source::kClsId,
        .name = agv::toolbox::image_source::kDisplayName,
        .pin_count = 5,
        .pins = kPluginPins,
        .property_count = 5,
        .properties = kPluginProperties,
        .property_defaults = kPluginDefaults
    };

}

AGV_EXTERN_C_BEGIN
    AGV_IMAGE_SOURCE_TOOL_API const char* GetToolClsID(void)
    {
        return agv::toolbox::image_source::kClsId;
    }

    AGV_IMAGE_SOURCE_TOOL_API agv::core::Tool* CreateToolInstance(const char* iid)
    {
        return new agv::toolbox::image_source::ImageSourceTool(iid != nullptr ? iid : "");
    }

    AGV_IMAGE_SOURCE_TOOL_API void DestroyToolInstance(agv::core::Tool* tool)
    {
        delete tool;
    }

    AGV_IMAGE_SOURCE_TOOL_API int32_t GetToolABIVersion(void)
    {
        return static_cast<int32_t>(agv::core::kToolAbiCurrent);
    }

    AGV_IMAGE_SOURCE_TOOL_API int32_t GetToolLayoutVersion(void)
    {
        return agv::core::kToolLayoutVersion;
    }

    AGV_IMAGE_SOURCE_TOOL_API const agv::core::ToolMetaC* GetToolMeta(void)
    {
        return &kPluginMeta;
    }
AGV_EXTERN_C_END
