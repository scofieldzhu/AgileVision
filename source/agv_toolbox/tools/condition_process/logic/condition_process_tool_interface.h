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
#ifndef __agv_toolbox_condition_process_tool_interface_h__
#define __agv_toolbox_condition_process_tool_interface_h__

#include <string>
#include "agile_vision/basic/basic_typedef.h"
#include "condition_process_tool_export.h"

namespace agv::core {
    class Tool;
}

namespace agv::toolbox::condition_process {

    /// @brief ConditionProcessTool 的第三方访问接口：只暴露工具语义 API，第三方链接逻辑插件即可调用。
    class AGV_CONDITION_PROCESS_TOOL_API ConditionProcessToolInterface
    {
    public:
        virtual ~ConditionProcessToolInterface() = default;

        /// @brief 底层 Tool 对象（通用引脚/运行操作）。
        virtual agv::core::Tool* tool() = 0;

        virtual void setThenProcessIid(const std::string& value) = 0;
        virtual std::string thenProcessIid() const = 0;

        virtual void setElseProcessIid(const std::string& value) = 0;
        virtual std::string elseProcessIid() const = 0;
    };

    /// @brief 从 Tool* 获取 ConditionProcessToolInterface；非本工具返回 nullptr。
    AGV_CONDITION_PROCESS_TOOL_API ConditionProcessToolInterface* AsConditionProcessToolInterface(agv::core::Tool* tool);

}

#endif
