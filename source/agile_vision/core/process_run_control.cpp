/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: process_run_control.cpp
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

#include "process_run_control.h"
#include "agile_vision/core/execution_scope.h"
#include "process.h"
#include "agile_vision/basic/log_service.h"

namespace agv::core::process_run_control {

    /// @brief 访问 Process 私有执行入口的桥，仅本模块内部使用。
    struct Access
    {
        static bool runInline(Process* child, ExecutionScope& scope)
        {
            return child->execute(scope, ProcessRunMode::kTopological);
        }
        static WkId lastWorkId(const Process* child, const Engine* engine)
        {
            return child->lastWorkIdFor(engine);
        }
    };

    bool RunChildInline(ProcessPtr child, ExecutionScope& scope)
    {
        if(child == nullptr || scope.engine == nullptr){
            AGV_LOG_ERROR("Invalid child process or engine for inline run!");
            return false;
        }
        // 内联执行在当前线程直接跑、不额外占用 worker，但同样要求父 Engine：
        // 子过程内的异步提交与并行层都需要引擎。
        return Access::runInline(child, scope);
    }

    WkId RunAsync(ProcessPtr child, ExecutionScope& scope)
    {
        if(scope.engine == nullptr || child == nullptr){
            AGV_LOG_ERROR("Invalid engine or child process for async run!");
            return kNullId;
        }
        return scope.engine->commit(child, Engine::ResultCallback(), &scope);
    }

    Engine::WaitResult Wait(ProcessPtr child, ExecutionScope& scope, std::chrono::milliseconds timeout)
    {
        if(scope.engine == nullptr || child == nullptr){
            AGV_LOG_ERROR("Invalid engine or child process for wait!");
            return Engine::WaitResult::kUnk;
        }
        auto work_id = scope.engine->get(child);
        if(work_id == kNullId){
            // 运行表可能已清理；用过程记录的最后工作号查询完成结果，从未提交则返回 kNotFound。
            work_id = Access::lastWorkId(child, scope.engine);
            if(work_id == kNullId){
                return Engine::WaitResult::kNotFound;
            }
        }
        return scope.engine->wait(work_id, timeout);
    }

    ProcessPtr FindChild(ProcessPtr host, const std::string& iid)
    {
        if(host == nullptr){
            return nullptr;
        }
        return host->getRoot()->findChild(iid, true);
    }

}
