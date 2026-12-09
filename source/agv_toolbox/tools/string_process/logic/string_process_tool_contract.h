/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_process_tool_contract.h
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
#ifndef __agv_toolbox_string_process_tool_contract_h__
#define __agv_toolbox_string_process_tool_contract_h__

/// @brief StringProcessTool 的逻辑插件“接口定义”（纯头文件契约）。
/// GUI 插件只依赖本契约：按 kClsId 与逻辑插件配对、取显示名与引脚/属性 key。
/// 本头文件不依赖 Qt、不链接逻辑 DLL，可被任意消费者安全 include。

namespace agv::toolbox::string_process {

    /// @brief 逻辑工具 clsid，与 stdtool 版本保持一致，保证序列化兼容。
    inline constexpr const char* kClsId = "6A571A8E-4C5B-4500-A5E7-6CB506DB1BDF";

    /// @brief 显示名（英文源文，UI 层再 tr()）。
    inline constexpr const char* kDisplayName = "String Process Tool";

    // ---- 引脚 key ----
    inline constexpr const char* kReferenceString = "ReferenceString";  // 输入 Pin（SingleString）

    // ---- 属性 key ----
    inline constexpr const char* kProcessIIDList = "ProcessIIDList";
    inline constexpr const char* kTriggerStringList = "TriggerStringList";
    inline constexpr const char* kTriggerModeList = "TriggerModeList";

}

#endif
