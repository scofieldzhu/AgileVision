/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: loop_process_tool.h  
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

#ifndef __agile_vision_stdtool_loop_process_tool_h__
#define __agile_vision_stdtool_loop_process_tool_h__

#include "agile_vision/core/tool.h"
#include "agile_vision/stdtool/stdtool_export.h"

namespace agv::stdtool {

    /// @brief 重复执行 ProcessIID 指定的子过程：固定 MaxIterations 次，或按 WhileCondition 输入循环；
    /// 子过程由所在 Process 拥有，这里按 iid 引用；循环体内的 BreakTool 可提前跳出，嵌套循环各自独立。
    class AGV_STDTOOL_API LoopProcessTool : public agv::core::Tool
    {
    public:
        inline static const agv::core::PinKey kWhileCondition{"WhileCondition"};
        inline static const agv::core::PinKey kIterationIndex{"IterationIndex"};
        inline static const agv::core::PinKey kMaxIterations{"MaxIterations"};
        inline static const agv::core::PinKey kProcessIID{"ProcessIID"};
        std::string getClsGuid()const override;
        LoopProcessTool(const std::string& iid);
        ~LoopProcessTool();

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;

    };

}

#endif
