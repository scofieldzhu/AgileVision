/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_schema.h  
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

#ifndef __studio_schema_h__
#define __studio_schema_h__

#include <array>
#include <string>
#include <vector>
#include "agile_vision/core/core_typedef.h"

namespace agv::studio {

    /// @brief 流程工作台支持的演示工具种类；每种对应一个 clsid 与一套参数模式。
    enum class ToolKind
    {
        kCapture = 0,
        kLocate,
        kMeasure,
        kDefect,
        kOcr,
        kLogic,
        kOutput
    };

    /// @brief 参数编辑器形态，QML 侧据此选择控件。
    enum class EditorKind
    {
        kRange = 0,
        kSelect,
        kText,
        kSwitch,
        kXywh,
        kTemplate
    };

    /// @brief 单个参数的编辑描述；取值本身存放在 Tool 的属性表里。
    struct ParamField
    {
        std::string key;
        std::string label;
        EditorKind editor = EditorKind::kText;
        int tab = 0; // 0 基本 / 1 高级 / 2 通信
        agv::core::DataType type = agv::core::DataType::kInt;
        double min_value = 0.0;
        double max_value = 0.0;
        double step = 1.0;
        int decimals = 0;
        std::string unit;
        std::vector<std::string> options;
        bool default_bool = false;
        int default_int = 0;
        double default_float = 0.0;
        std::string default_string;
        std::array<int, 4> xywh{0, 0, 0, 0};
    };

    /// @brief 一类工具的静态描述：显示名、clsid、参数模式与默认参数值。
    struct ToolSchema
    {
        ToolKind kind = ToolKind::kCapture;
        std::string type_key;   // QML/画布使用的类型标识，如 "locate"
        std::string display_name;
        std::string clsid;
        std::string sub_prefix;
        std::vector<ParamField> fields;
    };

    /// @brief 返回全部工具模式（进程内静态表）。
    const std::vector<ToolSchema>& ToolSchemas();

    /// @brief 按类型标识、clsid 或枚举查模式；找不到返回 nullptr。
    const ToolSchema* FindSchema(ToolKind kind);
    const ToolSchema* FindSchemaByType(const std::string& type_key);
    const ToolSchema* FindSchemaByClsid(const std::string& clsid);


}

#endif
