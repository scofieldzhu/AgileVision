/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: process_run_control.h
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

#ifndef __agile_vision_core_process_run_control_h__
#define __agile_vision_core_process_run_control_h__

#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/engine.h"

namespace agv::core {

    /// @brief 子过程运行控制：统一内联执行、异步提交、等待与按 iid 查找，避免各工具重复拼接 engine 调用。
    /// 执行引擎与取消令牌由调用方传入的 ExecutionScope 提供；参数无效时安全返回。
    namespace process_run_control
    {
        /// @brief 框架内部使用：在当前线程内联执行子过程（不占用引擎 worker）。
        /// 控制流工具需要"跑完子过程再继续"时使用；不属于 Engine/Process 的公共同步执行接口。
        AGV_CORE_API bool RunChildInline(ProcessPtr child, ExecutionScope& scope);

        /// @brief 异步提交子过程（挂到父取消令牌上），返回工作 ID；失败返回 kNullId。
        AGV_CORE_API WkId RunAsync(ProcessPtr child, ExecutionScope& scope);

        /// @brief 等待子过程完成。已完成返回 kOk，从未提交返回 kNotFound。
        AGV_CORE_API Engine::WaitResult Wait(ProcessPtr child, ExecutionScope& scope, std::chrono::milliseconds timeout);

        /// @brief 从宿主所属根进程按 iid 递归查找子过程。
        AGV_CORE_API ProcessPtr FindChild(ProcessPtr host, const std::string& iid);
    }

}

#endif
