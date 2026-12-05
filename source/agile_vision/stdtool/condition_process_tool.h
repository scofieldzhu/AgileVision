/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: condition_process_tool.h  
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

#ifndef __agile_vision_stdtool_condition_process_tool_h__
#define __agile_vision_stdtool_condition_process_tool_h__

#include "agile_vision/core/tool.h"
#include "agile_vision/stdtool/stdtool_export.h"

namespace agv::stdtool {

    /// @brief 按 Condition 输入选择子过程：ThenProcessIID / ElseProcessIID 指定两个子过程。
    /// 子过程由所在 Process 拥有，这里按 iid 引用；Condition 非 0 走 Then，为 0 走 Else，Else 未配置则跳过。
    class AGV_STDTOOL_API ConditionProcessTool : public agv::core::Tool
    {
    public:
        inline static const agv::core::PinKey kCondition{"Condition"};
        inline static const agv::core::PinKey kThenProcessIID{"ThenProcessIID"};
        inline static const agv::core::PinKey kElseProcessIID{"ElseProcessIID"};
        std::string getClsGuid()const override;
        ConditionProcessTool(const std::string& iid);
        ~ConditionProcessTool();

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;

    };

}

#endif
