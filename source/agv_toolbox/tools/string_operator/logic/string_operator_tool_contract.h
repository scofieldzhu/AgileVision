/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_tool_contract.h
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

#ifndef __agv_toolbox_string_operator_tool_contract_h__
#define __agv_toolbox_string_operator_tool_contract_h__

/// @brief StringOperatorTool 的逻辑插件“接口定义”（纯头文件契约）。
/// GUI 插件只依赖本契约：按 kClsId 与逻辑插件配对、取显示名与引脚/属性 key，并复用规则 ID 常量。
/// 本头文件不依赖 Qt、不链接逻辑 DLL，可被任意消费者安全 include。

namespace agv::toolbox::string_operator {

    /// @brief 逻辑工具 clsid，必须与 plugin_entry.cpp 的静态元数据一致。
    inline constexpr const char* kClsId = "F0F4A7C7-1F01-4B1E-A2BC-5E5A61114C46";

    /// @brief 显示名（英文源文，UI 层再 tr()）。
    inline constexpr const char* kDisplayName = "String Operator";

    // ---- 引脚 key ----
    inline constexpr const char* kInputString = "InputString";      // 输入 Pin（SingleString，optional）
    inline constexpr const char* kResult = "Result";                // 输出 Pin（SingleString）
    inline constexpr const char* kSuccess = "Success";              // 输出 Pin（SingleBool）
    inline constexpr const char* kErrorMessage = "ErrorMessage";    // 输出 Pin（SingleString）

    // ---- 属性 key ----
    inline constexpr const char* kOperation = "Operation";          // 处理规则 ID
    inline constexpr const char* kManualInput = "ManualInput";      // 手动输入文本
    inline constexpr const char* kUseUpstream = "UseUpstream";      // true=读上游绑定，false=读手动输入
    inline constexpr const char* kStartIndex = "StartIndex";        // 截取起始位置（从 0 开始）
    inline constexpr const char* kLength = "Length";                // 截取长度（按字符计）
    inline constexpr const char* kDelimiter = "Delimiter";          // 分割分隔符
    inline constexpr const char* kSegmentIndex = "SegmentIndex";    // 段号（从 1 开始）
    inline constexpr const char* kFindText = "FindText";            // 查找文本
    inline constexpr const char* kReplaceText = "ReplaceText";      // 替换文本
    inline constexpr const char* kAppendText = "AppendText";        // 拼接追加文本
    inline constexpr const char* kCaseTarget = "CaseTarget";        // 大小写目标

    // ---- 处理规则 ID：属性 Operation 的合法取值 ----
    inline constexpr const char* kOpTrim = "trim";
    inline constexpr const char* kOpSubstring = "substring";
    inline constexpr const char* kOpSplitPick = "split_pick";
    inline constexpr const char* kOpReplace = "replace";
    inline constexpr const char* kOpConcat = "concat";
    inline constexpr const char* kOpCaseConvert = "case_convert";

    // ---- 大小写转换目标：属性 CaseTarget 的合法取值 ----
    inline constexpr int kCaseLower = 0;
    inline constexpr int kCaseUpper = 1;

}

#endif
