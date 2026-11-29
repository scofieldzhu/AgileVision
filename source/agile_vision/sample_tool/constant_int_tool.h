/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: constant_int_tool.h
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
 
#ifndef __agile_vision_sample_tool_constant_int_tool_h__
#define __agile_vision_sample_tool_constant_int_tool_h__

#include "agile_vision/core/tool.h"

namespace agv::sample {

    /// @brief 示例插件工具：把整型属性 Value 写到输出引脚 Out。
    /// 该类型只存在于插件 DLL 内，宿主持有基类 Tool 指针，因此只能通过属性与引脚访问。
    class ConstantIntTool : public agv::core::Tool
    {
    public:
        static constexpr const char* kClsId = "3f5c9a41-6d2b-4e87-9a10-7c8d5e2f4b63";
        static constexpr const char* kValueKey = "Value";
        static constexpr const char* kOutKey = "Out";
        std::string getClsGuid()const override;
        ConstantIntTool(const std::string& iid);
        ~ConstantIntTool();

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
    };

}

#endif
