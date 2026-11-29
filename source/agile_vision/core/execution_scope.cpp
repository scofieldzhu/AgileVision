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

#include "execution_scope.h"

namespace agv::core {

    namespace
    {
        thread_local ExecutionScope* g_current_scope = nullptr;
    }

    void AbortToken::cancel()
    {
        cancelled_.store(true, std::memory_order_release);
    }

    bool AbortToken::cancelled() const
    {
        if(cancelled_.load(std::memory_order_acquire)){
            return true;
        }
        // 父级取消沿链向下生效；链深与嵌套层级一致，通常很浅。
        return parent_ != nullptr && parent_->cancelled();
    }

    void AbortToken::setParent(std::shared_ptr<AbortToken> parent)
    {
        parent_ = std::move(parent);
    }

    void LoopControl::requestBreak()
    {
        break_.store(true, std::memory_order_release);
    }

    bool LoopControl::breakRequested() const
    {
        return break_.load(std::memory_order_acquire);
    }

    void LoopControl::reset()
    {
        break_.store(false, std::memory_order_release);
    }

    bool ExecutionScope::isExpired() const
    {
        return has_deadline && std::chrono::steady_clock::now() >= deadline;
    }

    bool ExecutionScope::isCancelled() const
    {
        return abort != nullptr && abort->cancelled();
    }

    ExecutionScope* CurrentExecutionScope()
    {
        return g_current_scope;
    }

    Engine* CurrentEngine()
    {
        return g_current_scope != nullptr ? g_current_scope->engine : nullptr;
    }

    bool CurrentScopeCancelled()
    {
        return g_current_scope != nullptr && g_current_scope->isCancelled();
    }

    LoopControl* CurrentLoopControl()
    {
        return g_current_scope != nullptr ? g_current_scope->loop.get() : nullptr;
    }

    namespace detail
    {
        ScopeGuard::ScopeGuard(ExecutionScope* scope)
            : previous_(g_current_scope)
        {
            g_current_scope = scope;
        }

        ScopeGuard::~ScopeGuard()
        {
            g_current_scope = previous_;
        }
    }

}
