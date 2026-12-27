/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_tool.h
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

#ifndef __agv_toolbox_make_text_tool_h__
#define __agv_toolbox_make_text_tool_h__

#include <string>
#include "agile_vision/core/tool.h"
#include "make_text_tool_contract.h"
#include "make_text_tool_interface.h"

namespace agv::toolbox::make_text {

    /// @brief 生成文本工具：按 FormatText 中的 %d / %f / %s 占位符，把多路上游数据组合成一个文本字符串。
    /// 不声明任何输入 SinkPin；数据行（编号、数据链接、格式符）以三张等长 Property 列表存储，
    /// 运行时才按 RowData 中的 "工具名.引脚名" 解析同过程上游工具 SourcePin 并格式化写入 Text。
    /// 占位符个数必须与行数一致，未绑定行、引用悬空或上游无值会导致本次执行失败，不覆盖旧结果。
    class MakeTextTool : public agv::core::Tool, public MakeTextToolInterface
    {
    public:
        std::string getClsGuid() const override;
        // MakeTextToolInterface 实现
        agv::core::Tool* tool() override { return this; }
        void setFormatText(const agv::String& value) override;
        agv::String formatText() const override;
        void setDataCount(int value) override;
        int dataCount() const override;
        void setRowData(int index, const agv::String& value) override;
        agv::String rowData(int index) const override;
        int rowIndex(int index) const override;
        void setRowFormat(int index, const agv::String& value) override;
        agv::String rowFormat(int index) const override;
        void setWriteLog(bool value) override;
        bool writeLog() const override;
        MakeTextTool(const std::string& iid);
        ~MakeTextTool() override;

    private:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
        /// @brief 初始化默认三行属性列表（编号 1..3、空数据链接、默认格式符）。
        void initializeDefaultRows();
        /// @brief 按第 index 行的数据链接解析上游 SourcePin，并按 spec 格式化；失败返回 false。
        bool formatRowValue(int index, const agv::String& spec, agv::String* text, agv::String* reason) const;
    };

}

#endif
