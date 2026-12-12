/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_tool.h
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

#ifndef __agv_toolbox_string_operator_tool_h__
#define __agv_toolbox_string_operator_tool_h__

#include "agile_vision/core/tool.h"
#include "string_operator_tool_contract.h"
#include "string_operator_tool_interface.h"

namespace agv::toolbox::string_operator {

    /// @brief 字符串处理工具：对输入字符串执行一种处理规则，输出结果、成功标记与失败原因。
    /// 输入既可以是手动输入的属性文本，也可以是上游绑定的字符串输出；两者互斥，由 UseUpstream 选择。
    class StringOperatorTool : public agv::core::Tool, public StringOperatorToolInterface
    {
    public:
        std::string getClsGuid()const override;
        // StringOperatorToolInterface 实现
        agv::core::Tool* tool() override{ return this; }
        void setOperation(const agv::String& value) override;
        agv::String operation() const override;
        void setManualInput(const agv::String& value) override;
        agv::String manualInput() const override;
        void setUseUpstream(bool value) override;
        bool useUpstream() const override;
        StringOperatorTool(const std::string& iid);
        ~StringOperatorTool() override;

    private:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
        /// @brief 解析输入并执行规则；失败时只置 Success=false 与 ErrorMessage，不中断整条流程。
        bool evaluate(agv::String* result, agv::String* error) const;
        /// @brief 按 UseUpstream 解析输入文本；两种来源都失败时写 error。
        bool resolveInput(agv::String* input, agv::String* error) const;
    };

}

#endif
