/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: engine.h  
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
#ifndef __agile_vision_core_execution_scope_h__
#define __agile_vision_core_execution_scope_h__

#include <atomic>
#include <chrono>
#include <memory>
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/core_typedef.h"

namespace agv::core {

    class Engine;

    /// @brief 协作取消令牌：一次运行一个，父子过程与工具共享。
    class AGV_CORE_API AbortToken
    {
    public:
        void cancel();
        bool cancelled()const;
        /// @brief 挂接父令牌：父级取消视为本级取消（方向单向，子取消不影响父）。
        /// 仅在工作创建阶段设置，运行期只读。
        void setParent(std::shared_ptr<AbortToken> parent);

    private:
        std::atomic_bool cancelled_{false};
        std::shared_ptr<AbortToken> parent_;
    };

    /// @brief 循环控制：LoopProcessTool 为每次迭代创建，BreakTool 置位、循环体消费。
    /// 嵌套循环各自持有一份，Break 只影响最近一层。
    class AGV_CORE_API LoopControl
    {
    public:
        void requestBreak();
        bool breakRequested()const;
        void reset();

    private:
        std::atomic_bool break_{false};
    };

    /// @brief 一次执行的上下文：引擎、根工作号、取消令牌与可选截止时间。
    /// 由 Engine::commit / syncRunProcess 创建，沿执行路径显式下传；子过程复用父 scope。
    struct AGV_CORE_API ExecutionScope
    {
        Engine* engine = nullptr;
        WkId root_work_id = kNullId;
        std::shared_ptr<AbortToken> abort;
        /// @brief 当前迭代的循环控制；不在循环内时为 nullptr。
        std::shared_ptr<LoopControl> loop;
        bool has_deadline = false;
        std::chrono::steady_clock::time_point deadline{};
        bool isExpired()const;
        bool isCancelled()const;
    };

    /// @brief 当前线程正在执行的 scope；没有时返回 nullptr。
    AGV_CORE_API ExecutionScope* CurrentExecutionScope();
    /// @brief 当前线程可见的引擎（scope 优先）；没有时返回 nullptr。
    AGV_CORE_API Engine* CurrentEngine();
    /// @brief 当前 scope 是否已取消；没有 scope 时返回 false。
    AGV_CORE_API bool CurrentScopeCancelled();
    /// @brief 当前迭代的循环控制；不在循环内时返回 nullptr。
    AGV_CORE_API LoopControl* CurrentLoopControl();

    namespace detail
    {
        /// @brief 把 scope 绑定到当前线程，析构时恢复上一个（支持嵌套）。
        class AGV_CORE_API ScopeGuard
        {
        public:
            explicit ScopeGuard(ExecutionScope* scope);
            ~ScopeGuard();
            ScopeGuard(const ScopeGuard&) = delete;
            ScopeGuard& operator=(const ScopeGuard&) = delete;

        private:
            ExecutionScope* previous_ = nullptr;
        };
    }

}

#endif
