/*
 *   AgileVision smoke test: self-contained, non-interactive checks for the
 *   framework's critical serialization and data-buffer invariants.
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

#ifndef __agile_vision_smoke_test_test_common_h__
#define __agile_vision_smoke_test_test_common_h__

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "agile_vision/core/data_spec.h"
#include "agile_vision/core/engine.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"

namespace test_support {

    inline int gFailures = 0;


    inline void Check(bool ok, const char* case_name)
    {
        if(!ok){
            std::printf("[FAIL] %s\n", case_name);
            ++gFailures;
        }else{
            std::printf("[ OK ] %s\n", case_name);
        }
        // 崩溃/断言退出时 stdout 可能未刷新，逐条刷新以便定位最后一个通过的用例。
        std::fflush(stdout);
    }


    class TestTool : public agv::core::Tool
    {
    public:
        std::string getClsGuid()const override{ return "test-tool"; }
        int runCount()const{ return run_count_; }
        void addTestSourcePin(const agv::core::PinKey& key, std::shared_ptr<agv::core::SourcePin> pin){ addSourcePin(key, pin); }
        void addTestSinkPin(const agv::core::PinKey& key, std::shared_ptr<agv::core::SinkPin> pin){ addSinkPin(key, pin); }
        bool declareTestSinkPins(std::initializer_list<agv::core::PinDecl> pins){ return declareSinkPins(pins); }
        bool declareTestProperty(const agv::core::PinKey& key, const agv::core::DataSpec& spec){ return declareProperty(key, spec); }
        bool declareTestProperty(const agv::core::PinKey& key, const agv::core::DataSpec& spec, int default_value)
        {
            return declareProperty(key, spec, agv::String(), default_value);
        }
        void setTestPropertyValidator(agv::core::Tool::PropertyValidator validator)
        {
            setPropertyValidator(std::move(validator));
        }
        void setTestPropertyChangedHandler(agv::core::Tool::PropertyChangedHandler handler)
        {
            setPropertyChangedHandler(std::move(handler));
        }
        agv::core::SourcePin* sourcePin(const agv::core::PinKey& key){ return getSourcePin(key); }
        agv::core::SinkPin* sinkPin(const agv::core::PinKey& key){ return getSinkPin(key); }
        void setOrderLog(std::vector<std::string>* log, std::mutex* mutex)
        {
            order_log_ = log;
            order_mutex_ = mutex;
        }

        TestTool(const std::string& iid, bool result)
            : agv::core::Tool(iid),
              result_(result)
        {
            // 测试夹具的固定布局：与绝大多数用例使用的 in/out 一致；
            // 需要额外端口时在首次连接/运行前动态添加（布局尚未封闭）。
            declareSinkPins({{"in", agv::core::DataSpec::SingleInt(), "in", true}});
            declareSourcePins({{"out", agv::core::DataSpec::SingleInt(), "out"}});
        }
    protected:
        bool requestOutputData(agv::core::ExecutionScope&)override
        {
            ++run_count_;
            if(order_log_ != nullptr && order_mutex_ != nullptr){
                std::lock_guard lk(*order_mutex_);
                order_log_->push_back(iid());
            }
            return result_;
        }
    private:
        bool result_ = true;
        int run_count_ = 0;
        std::vector<std::string>* order_log_ = nullptr;
        std::mutex* order_mutex_ = nullptr;
    };

    inline agv::core::ExecutionScope MakeTestScope()
    {
        agv::core::ExecutionScope scope;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        return scope;
    }

    /// @brief 测试辅助：调用方自行实现的同步执行（commit + wait）；core 不再提供同步入口。
    inline bool RunProcessSync(agv::core::Engine& engine, agv::core::Process* process, agv::core::ExecutionScope& scope,
        agv::core::ProcessRunMode mode = agv::core::ProcessRunMode::kTopological)
    {
        if(process == nullptr){
            return false;
        }
        const auto work_id = engine.commit(process, agv::core::Engine::ResultCallback(), &scope, mode);
        if(work_id == agv::core::kNullId){
            return false;
        }
        if(engine.wait(work_id, std::chrono::seconds(5)) != agv::core::Engine::WaitResult::kOk){
            return false;
        }
        agv::core::WorkResult result;
        return engine.getResult(work_id, &result) && result.success;
    }

    inline bool RunProcessSync(agv::core::Process* process, agv::core::ProcessRunMode mode = agv::core::ProcessRunMode::kTopological)
    {
        agv::core::Engine engine(2);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        return RunProcessSync(engine, process, scope, mode);
    }

    class CountingTool : public agv::core::Tool
    {
    public:
        CountingTool(const std::string& iid, std::shared_ptr<int> counter)
            : agv::core::Tool(iid),
              counter_(std::move(counter))
        {
        }
        std::string getClsGuid()const override{ return "counting-tool"; }

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            ++(*counter_);
            return true;
        }

    private:
        std::shared_ptr<int> counter_;
    };

    class AtomicCountingTool : public agv::core::Tool
    {
    public:
        AtomicCountingTool(const std::string& iid, std::shared_ptr<std::atomic<int>> counter)
            : agv::core::Tool(iid),
              counter_(std::move(counter))
        {
        }
        std::string getClsGuid()const override{ return "atomic-counting-tool"; }

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            counter_->fetch_add(1);
            return true;
        }

    private:
        std::shared_ptr<std::atomic<int>> counter_;
    };

}

#endif
