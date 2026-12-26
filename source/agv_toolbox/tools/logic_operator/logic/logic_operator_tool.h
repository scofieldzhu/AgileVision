/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_tool.h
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

#ifndef __agv_toolbox_logic_operator_tool_h__
#define __agv_toolbox_logic_operator_tool_h__

#include <string>
#include "agile_vision/core/tool.h"
#include "logic_operator_tool_contract.h"
#include "logic_operator_tool_interface.h"

namespace agv::toolbox::logic_operator {

    /// @brief 逻辑运算工具：对订阅的多路布尔判定（或非零数值）执行 AND / OR / NOT / NAND / NOR。
    /// 运算数据按行组织：第 n 行连接 Bool 引脚 DataN 或 Int 引脚 ValueN（由上游输出类型决定），
    /// 行数由属性 DataCount 决定；未绑定行在运行时视为配置不完整，工具执行失败。
    class LogicOperatorTool : public agv::core::Tool, public LogicOperatorToolInterface
    {
    public:
        std::string getClsGuid() const override;
        // LogicOperatorToolInterface 实现
        agv::core::Tool* tool() override { return this; }
        void setOperation(const agv::String& value) override;
        agv::String operation() const override;
        void setDataCount(int value) override;
        int dataCount() const override;
        void setContinuous(bool value) override;
        bool continuous() const override;
        LogicOperatorTool(const std::string& iid);
        ~LogicOperatorTool() override;

    private:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
        /// @brief 读取第 index 行已订阅的数据：Bool 引脚取布尔值，Int 引脚取非零判定；未绑定返回 false。
        bool readRowValue(int index, bool* value, std::string* reason) const;
    };

}

#endif
