/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: condition_process_tool.h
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
#ifndef __agv_toolbox_condition_process_tool_h__
#define __agv_toolbox_condition_process_tool_h__

#include "agile_vision/core/tool.h"
#include "condition_process_tool_contract.h"
#include "condition_process_tool_interface.h"

namespace agv::toolbox::condition_process {

    /// @brief Condition Process Tool 的逻辑实现（插件内类型，宿主经基类 Tool 指针访问）。
    class ConditionProcessTool : public agv::core::Tool, public ConditionProcessToolInterface
    {
    public:
        std::string getClsGuid()const override;
        // ConditionProcessToolInterface 实现
        agv::core::Tool* tool() override{ return this; }
        void setThenProcessIid(const std::string& value) override;
        std::string thenProcessIid() const override;
        void setElseProcessIid(const std::string& value) override;
        std::string elseProcessIid() const override;
        ConditionProcessTool(const std::string& iid);
        ~ConditionProcessTool() override;

    private:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
    };

}

#endif
