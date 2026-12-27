/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_tool_contract.h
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

#ifndef __agv_toolbox_make_text_tool_contract_h__
#define __agv_toolbox_make_text_tool_contract_h__

/// @brief MakeTextTool 的逻辑插件“接口定义”（纯头文件契约）。
/// GUI 插件只依赖本契约：按 kClsId 与逻辑插件配对、取显示名与引脚/属性 key、复用格式符常量。
/// 本头文件不依赖 Qt、不链接逻辑 DLL，可被任意消费者安全 include。

namespace agv::toolbox::make_text {

    /// @brief 逻辑工具 clsid，必须与 plugin_entry.cpp 的静态元数据一致。
    inline constexpr const char* kClsId = "make-text-tool";

    /// @brief 显示名（英文源文，UI 层再 tr()）。
    inline constexpr const char* kDisplayName = "MakeText";

    /// @brief 数据行数量范围与默认值。
    inline constexpr int kMinDataCount = 1;
    inline constexpr int kMaxDataCount = 8;
    inline constexpr int kDefaultDataCount = 3;

    /// @brief 默认格式文本，对应手册示例「位置X=%d, 位置Y=%d, 角度=%.2f」。
    inline constexpr const char* kDefaultFormatText = "X=%d, Y=%d, Angle=%.2f";

    /// @brief 数据引用 "工具名.引脚名" 的分隔符（工具名可含点，取最后一个分隔符切分）。
    inline constexpr char kReferenceSeparator = '.';

    // ---- 输出引脚 key ----
    inline constexpr const char* kText = "Text";                 // String：生成的文本字符串

    // ---- 属性 key ----
    inline constexpr const char* kFormatText = "FormatText";     // 固定文本 + 格式占位符
    inline constexpr const char* kWriteLog = "WriteLog";         // 是否把生成文本写入日志栏
    /// @brief 数据行列表（三表等长，1..8 行）：编号、数据链接、格式符。
    /// 不创建输入 SinkPin，运行时按 RowData 的 "工具名.引脚名" 解析上游 SourcePin 并格式化。
    inline constexpr const char* kRowIndexes = "RowIndexes";     // Int 动态数组：行编号 1..N
    inline constexpr const char* kRowData = "RowData";           // String 动态数组：上游引用 "工具名.引脚名"
    inline constexpr const char* kRowFormats = "RowFormats";     // String 动态数组：%d / %f / %.Nf / %s

    // ---- 格式符常量：状态值和整数 %d、浮点数 %f（支持 %.2f 精度）、字符串 %s ----
    inline constexpr const char* kFormatInt = "%d";
    inline constexpr const char* kFormatFloat = "%f";
    inline constexpr const char* kFormatString = "%s";
    inline constexpr const char* kFormatFloat2 = "%.2f";

}

#endif
