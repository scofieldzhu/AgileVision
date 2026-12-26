/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_tool_contract.h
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

#ifndef __agv_toolbox_logic_operator_tool_contract_h__
#define __agv_toolbox_logic_operator_tool_contract_h__

/// @brief LogicOperatorTool 的逻辑插件“接口定义”（纯头文件契约）。
/// GUI 插件只依赖本契约：按 kClsId 与逻辑插件配对、取显示名与引脚/属性 key、复用运算类型 ID。
/// 本头文件不依赖 Qt、不链接逻辑 DLL，可被任意消费者安全 include。

namespace agv::toolbox::logic_operator {

    /// @brief 逻辑工具 clsid，必须与 plugin_entry.cpp 的静态元数据一致。
    inline constexpr const char* kClsId = "logic-operator-tool";

    /// @brief 显示名（英文源文，UI 层再 tr()）。
    inline constexpr const char* kDisplayName = "LogicOperator";

    // ---- 运算类型 ID：属性 Operation 的合法取值 ----
    inline constexpr const char* kOpAnd = "AND";     // 所有输入都为真
    inline constexpr const char* kOpOr = "OR";       // 至少一个输入为真
    inline constexpr const char* kOpNot = "NOT";     // 对单个输入取反
    inline constexpr const char* kOpNand = "NAND";   // 不是所有输入都为真
    inline constexpr const char* kOpNor = "NOR";     // 所有输入都为假

    /// @brief 运算数据行数上限；NOT 固定 1 行，其余至少 2 行。
    inline constexpr int kMinDataCount = 2;
    inline constexpr int kMaxDataCount = 6;
    inline constexpr int kDefaultDataCount = 3;

    /// @brief 输入引脚 key：第 n 行（n=1..6）对应一对可选输入引脚。
    /// DataN 接收 Bool 上游输出（检测判定结果）；ValueN 接收 Int 上游输出（模块状态/数值，非 0 视为真）。
    /// 两族并存的代价是元数据有 12 个输入引脚，但这是框架「引脚类型静态严格兼容」下同时支持两类上游的唯一方式。
    inline constexpr const char* kDataPinKeys[] = {"Data1", "Data2", "Data3", "Data4", "Data5", "Data6"};
    inline constexpr const char* kValuePinKeys[] = {"Value1", "Value2", "Value3", "Value4", "Value5", "Value6"};

    // ---- 输出引脚 key ----
    inline constexpr const char* kResult = "Result";             // Bool：运算结果 1/0
    inline constexpr const char* kResultString = "ResultString"; // String："OK" / "NG"
    inline constexpr const char* kModuleStatus = "ModuleStatus"; // Int：本模块判定 1=OK / 0=NG（区别于基类 Status 的执行状态）

    // ---- 属性 key ----
    inline constexpr const char* kOperation = "Operation";       // 运算类型 ID
    inline constexpr const char* kDataCount = "DataCount";       // 运算数据行数（1..6）
    inline constexpr const char* kContinuous = "Continuous";     // 连续执行界面偏好

}

#endif
