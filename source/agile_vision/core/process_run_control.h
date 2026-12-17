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

    /// @brief 子过程运行控制：仅保留需要私有访问/等待语义的两项能力——内联执行与按过程等待。
    /// 异步提交直接调用 scope.engine->commit(child, cb, &scope)，按 iid 查找直接调用 Process::findChild。
    namespace process_run_control
    {
        /// @brief 框架内部使用：在当前线程内联执行子过程（不占用引擎 worker）。
        /// 控制流工具需要"跑完子过程再继续"时使用；不属于 Engine/Process 的公共同步执行接口。
        AGV_CORE_API bool RunChildInline(ProcessPtr child, ExecutionScope& scope);

        /// @brief 等待子过程完成。已完成返回 kOk，从未提交返回 kNotFound。
        AGV_CORE_API Engine::WaitResult Wait(ProcessPtr child, ExecutionScope& scope, std::chrono::milliseconds timeout);

    }

}

#endif
