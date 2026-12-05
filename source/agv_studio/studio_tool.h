/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_tool.h  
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

#ifndef __studio_tool_h__
#define __studio_tool_h__

#include "agile_vision/core/tool.h"
#include "studio_schema.h"

namespace agv::studio {

    class FrameSimulator;

    /// @brief 工作台的演示工具：引脚布局固定，参数由 schema 在构造期声明为 Tool 属性。
    /// 这样属性面板、拓扑序列化与执行引擎共用同一份真相源，UI 不再维护第二套参数表。
    class StudioTool final : public agv::core::Tool
    {
    public:
        StudioTool(ToolKind kind, const std::string& iid, FrameSimulator* simulator = nullptr);
        ~StudioTool() override;
        std::string getClsGuid() const override;
        ToolKind kind() const{ return kind_; }

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;

    private:
        void declareSchemaProperties(const ToolSchema& schema);

        ToolKind kind_;
        FrameSimulator* simulator_ = nullptr;
    };

}

#endif
