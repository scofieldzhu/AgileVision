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

#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/basic/str_util.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/data_spec.h"
#include "agile_vision/core/engine.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/global_variable.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"
#include "agile_vision/core/relationship_network.h"
#include "agile_vision/core/serialization_frame.h"
#include "agile_vision/core/tool.h"
#include "agile_vision/core/tool_factory.h"
#include "agile_vision/core/tool_metadata.h"
#include "agile_vision/core/topology_codec.h"
#include "agile_vision/graphics/array_x.hpp"
#include "agile_vision/graphics/circle.hpp"
#include "agile_vision/graphics/dict_proxy.hpp"
#include "agile_vision/graphics/line.hpp"
#include "agile_vision/graphics/point_set.hpp"
#include "agile_vision/graphics/rect.hpp"
#include "agile_vision/graphics/roi.hpp"
#include "agile_vision/graphics/text.h"
#include "agile_vision/graphics/vec_proxy.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <future>
#include <thread>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "test_common.h"

using namespace test_support;

namespace {


    void TestProcessRunsAllToolsOnFailure()
    {
        // 首个工具失败不得短路跳过后续工具（原 s = s && t->run() 的行为）。
        auto fail_tool = std::make_unique<TestTool>("fail", false);
        auto* fail_tool_p = fail_tool.get();
        auto ok_tool = std::make_unique<TestTool>("ok", true);
        auto* ok_tool_p = ok_tool.get();
        agv::core::Process proc("p");
        proc.appendTool(std::move(fail_tool));
        proc.appendTool(std::move(ok_tool));
        const bool run_result = RunProcessSync(&proc);
        Check(!run_result && fail_tool_p->runCount() == 1 && ok_tool_p->runCount() == 1, "Process runs all tools even if an earlier one fails");
    }

    void TestDataflowCycleDetection()
    {
        // A -> B -> A 的环必须被判出；断开一条边后应无环。
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("b", true);
        auto* tool_b_p = tool_b.get();
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::Process process("cyc");
        process.appendTool(std::move(tool_a));
        process.appendTool(std::move(tool_b));
        // B 的输出回连 B 的输入形成自环，用于验证环检测。
        tool_b_p->addTestSourcePin("self_out", std::make_shared<agv::core::SourcePin>(spec));
        agv::core::SourcePin* self_pi;
        self_pi = tool_b_p->sourcePin("self_out");
        Check(tool_b_p->connect("in", self_pi), "Self loop connection established");
        agv::core::Engine engine(1);
        const auto cyclic_id = engine.commit(&process, agv::core::Engine::ResultCallback());
        Check(cyclic_id != agv::core::kNullId, "Cyclic process work submitted");
        Check(engine.wait(cyclic_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Cyclic work completes");
        agv::core::WorkResult cyclic_result;
        Check(engine.getResult(cyclic_id, &cyclic_result) && !cyclic_result.success, "Process detects dataflow cycle");
        tool_b_p->connect("in", nullptr);
        const auto acyclic_id = engine.commit(&process, agv::core::Engine::ResultCallback());
        Check(acyclic_id != agv::core::kNullId, "Acyclic process work submitted");
        Check(engine.wait(acyclic_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Acyclic work completes");
        agv::core::WorkResult acyclic_result;
        Check(engine.getResult(acyclic_id, &acyclic_result) && acyclic_result.success, "Process passes acyclic dataflow");
    }

    void TestDataSpecCompatibility()
    {
        using agv::core::DataSpec;
        using agv::core::DataType;
        const auto single_int = DataSpec::SingleInt();
        const auto dynamic_int = DataSpec::DynamicArray(DataType::kInt);
        const auto fixed_int_4 = DataSpec::StaticArray(DataType::kInt, 4);
        Check(single_int.compatibleWith(DataSpec::SingleInt()), "Same scalar DataSpec stays compatible");
        Check(dynamic_int.compatibleWith(fixed_int_4) && fixed_int_4.compatibleWith(dynamic_int),
            "Dynamic array length is a compatible wildcard for static arrays");
        Check(dynamic_int.compatibleWith(single_int) && single_int.compatibleWith(dynamic_int),
            "Dynamic array length is a compatible wildcard for scalar");
        Check(!DataSpec::StaticArray(DataType::kInt, 3).compatibleWith(fixed_int_4),
            "Different fixed array lengths remain incompatible");
        Check(!single_int.compatibleWith(DataSpec::SingleFloat()), "Different major types remain incompatible");
        Check(!single_int.compatibleWith(DataSpec{}), "Invalid kUnk DataSpec remains incompatible");
    }

    void TestConnectRejectsIncompatibleSpec()
    {
        // 布局封闭前追加一个 float 输出，用于制造类型不兼容的连接。
        auto producer = std::make_unique<TestTool>("compat_producer", true);
        auto* producer_p = producer.get();
        auto consumer = std::make_unique<TestTool>("compat_consumer", true);
        auto* consumer_p = consumer.get();
        producer_p->addTestSourcePin("fout", std::make_shared<agv::core::SourcePin>(agv::core::DataSpec::SingleFloat()));
        auto* int_source = producer_p->sourcePin("out");
        auto* float_source = producer_p->sourcePin("fout");
        Check(consumer_p->connect("in", int_source), "Compatible connection accepted");
        Check(!consumer_p->connect("in", float_source), "Incompatible connection rejected");
        Check(consumer_p->sinkPin("in")->source() == int_source, "Rejected connection keeps the previous binding");
    }

    void TestTopologicalOrder()
    {
        // 构造 A -> B -> C 链，但按 C、A、B 的顺序插入工具，验证拓扑序恢复依赖顺序。
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("topo_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("topo_b", true);
        auto* tool_b_p = tool_b.get();
        auto tool_c = std::make_unique<TestTool>("topo_c", true);
        auto* tool_c_p = tool_c.get();
        // A 作为链头只需输出引脚；B、C 各需输入引脚。避免未绑定的必选输入导致兼容校验失败。
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_c_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* a_to_b;
        a_to_b = tool_a_p->sourcePin("out");
        Check(tool_b_p->connect("in", a_to_b), "A->B connection for topo test");
        agv::core::SourcePin* b_to_c;
        b_to_c = tool_b_p->sourcePin("out");
        Check(tool_c_p->connect("in", b_to_c), "B->C connection for topo test");

        agv::core::Process proc("topo_root");
        proc.appendTool(std::move(tool_c));
        proc.appendTool(std::move(tool_a));
        proc.appendTool(std::move(tool_b));
        agv::core::RelationshipNetwork network;
        network.buildFrom(&proc, false);
        Check(!network.checkCycle(), "Topological graph is acyclic");
        std::vector<agv::core::ConstToolPtr> order;
        const bool sorted_ok = network.topologicalSort(order);
        const bool size_ok = order.size() == 3;
        int pos_a = -1, pos_b = -1, pos_c = -1;
        for(size_t i = 0; i < order.size(); ++i){
            if(order[i]->iid() == "topo_a"){
                pos_a = (int)i;
            }
            if(order[i]->iid() == "topo_b"){
                pos_b = (int)i;
            }
            if(order[i]->iid() == "topo_c"){
                pos_c = (int)i;
            }
        }
        Check(sorted_ok && size_ok && pos_a < pos_b && pos_b < pos_c, "Topological sort restores source-before-sink order");
        Check(RunProcessSync(&proc), "Process runs tools in topological order");
    }

    void TestTopologicalSortRejectsCycle()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("cyc_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("cyc_b", true);
        auto* tool_b_p = tool_b.get();
        for(auto* tool : {tool_a_p, tool_b_p}){
            tool->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
            tool->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        }
        agv::core::SourcePin* a_to_b;
        a_to_b = tool_a_p->sourcePin("out");
        tool_b_p->connect("in", a_to_b);
        agv::core::SourcePin* b_to_a;
        b_to_a = tool_b_p->sourcePin("out");
        tool_a_p->connect("in", b_to_a);
        agv::core::Process proc("cyc_root");
        proc.appendTool(std::move(tool_a));
        proc.appendTool(std::move(tool_b));
        agv::core::RelationshipNetwork network;
        network.buildFrom(&proc, false);
        std::vector<agv::core::ConstToolPtr> order;
        Check(!network.topologicalSort(order), "Topological sort rejects cyclic graph");
        Check(!RunProcessSync(&proc), "Process refuses topological run on cycle");
        Check(!RunProcessSync(&proc, agv::core::ProcessRunMode::kParallelLayers), "Process refuses parallel run on cycle");
    }

    void TestProcessRunControlInline()
    {
        agv::core::Engine engine(2);
        agv::core::Process host("runner_host");
        agv::core::Process child("runner_child");
        auto tool = std::make_unique<TestTool>("runner_tool", true);
        auto* tool_p = tool.get();
        child.appendTool(std::move(tool));

        agv::core::ExecutionScope scope;
        scope.engine = &engine;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        Check(agv::core::process_run_control::RunChildInline(&child, scope), "process_run_control inline child run succeeds");
        Check(tool_p->runCount() == 1, "process_run_control inline child run executes child tool");
        agv::core::ExecutionScope empty_scope;
        Check(!agv::core::process_run_control::RunChildInline(&child, empty_scope), "process_run_control inline run rejects a scope without engine");
        Check(tool_p->runCount() == 1, "Rejected inline run executes no tool");
    }

    void TestSyncRunProcessPropagatesFailure()
    {
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        agv::core::Process fail_proc("sync_fail");
        fail_proc.appendTool(std::make_unique<TestTool>("sync_fail_tool", false));
        Check(!RunProcessSync(engine, &fail_proc, scope), "Async execution propagates tool failure");

        agv::core::Process ok_proc("sync_ok");
        ok_proc.appendTool(std::make_unique<TestTool>("sync_ok_tool", true));
        Check(RunProcessSync(engine, &ok_proc, scope), "Async execution reports success");
    }

    void TestWorkResultCallbackAndQuery()
    {
        agv::core::Engine engine(2);
        agv::core::Process proc("async_result");
        proc.appendTool(std::make_unique<TestTool>("async_result_tool", true));
        std::promise<agv::core::WorkResult> captured;
        auto captured_future = captured.get_future();
        const auto wid = engine.commit(
            &proc,
            [&captured](const agv::core::WorkResult& result){
                captured.set_value(result);
            }
        );
        Check(wid != agv::core::kNullId, "Engine commit returns work id");
        Check(engine.wait(wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Engine wait reports completed work");
        const auto result = captured_future.get();
        Check(result.work_id == wid && result.success && !result.cancelled && result.error.empty(), "Result callback carries work result");

        agv::core::WorkResult queried;
        Check(engine.getResult(wid, &queried) && queried.work_id == wid && queried.success, "Completed result is queryable after work table cleanup");
        Check(engine.wait(999999u, std::chrono::milliseconds(0)) == agv::core::Engine::WaitResult::kNotFound, "Engine wait distinguishes never-submitted work");
    }

    void TestEngineAggregatesWork()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("agg_proc");
        process->appendTool(std::make_unique<TestTool>("agg_tool", true));
        const auto work_id = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(work_id != agv::core::kNullId, "Engine commits process for aggregation");
        Check(engine.wait(work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Engine wait completes submitted work");
        agv::core::WorkResult result;
        Check(engine.getResult(work_id, &result) && result.success, "Engine exposes aggregated work result");
        Check(!engine.getResult(agv::core::kNullId, &result), "Engine rejects unknown work result");
    }

    void TestDataBufferSnapshotIsolation()
    {
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kInt, 2));
        buf.setIntValue(7, 0);
        const auto old_version = buf.version();
        auto snap = buf.snapshot();
        buf.setIntValue(9, 0);
        Check(snap.getIntValue(0).value_or(-1) == 7 && buf.getIntValue(0).value_or(-1) == 9, "DataBuffer snapshot stays stable after source write");
        Check(snap.version() == old_version && buf.version() > old_version, "DataBuffer version advances on write");
    }

    void TestParallelLayersRespectDependencies()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("par_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("par_b", true);
        auto* tool_b_p = tool_b.get();
        auto tool_c = std::make_unique<TestTool>("par_c", true);
        auto* tool_c_p = tool_c.get();
        auto tool_d = std::make_unique<TestTool>("par_d", true);
        auto* tool_d_p = tool_d.get();
        // A -> B -> C 构成依赖链；D 无依赖，应与 A 处于同一层。
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_c_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* a_to_b;
        a_to_b = tool_a_p->sourcePin("out");
        tool_b_p->connect("in", a_to_b);
        agv::core::SourcePin* b_to_c;
        b_to_c = tool_b_p->sourcePin("out");
        tool_c_p->connect("in", b_to_c);

        std::vector<std::string> order;
        std::mutex order_mutex;
        for(auto* tool : {tool_a_p, tool_b_p, tool_c_p, tool_d_p}){
            tool->setOrderLog(&order, &order_mutex);
        }
        agv::core::Process proc("par_root");
        // 故意打乱插入顺序，验证顺序由依赖而非配置顺序决定。
        proc.appendTool(std::move(tool_c));
        proc.appendTool(std::move(tool_d));
        proc.appendTool(std::move(tool_b));
        proc.appendTool(std::move(tool_a));

        agv::core::RelationshipNetwork network;
        network.buildFrom(&proc, false);
        std::vector<std::vector<agv::core::ToolPtr>> levels;
        Check(network.topologicalLevels(levels) && levels.size() == 3, "Topological layering groups independent tools");
        Check(RunProcessSync(&proc, agv::core::ProcessRunMode::kParallelLayers), "Process runs all tools in parallel layers");
        const auto pos = [&order](const std::string& iid){
            auto it = std::find(order.begin(), order.end(), iid);
            return it == order.end() ? -1 : static_cast<int>(it - order.begin());
        };
        Check(pos("par_a") >= 0 && pos("par_a") < pos("par_b") && pos("par_b") < pos("par_c"), "Parallel layers respect source-before-sink order");
        Check(pos("par_d") >= 0, "Independent tool runs in parallel schedule");
    }

    void TestParallelLayersPropagateFailure()
    {
        auto tool_a = std::make_unique<TestTool>("pf_a", false);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("pf_b", true);
        auto* tool_b_p = tool_b.get();
        agv::core::Process proc("pf_root");
        proc.appendTool(std::move(tool_a));
        proc.appendTool(std::move(tool_b));
        const bool parallel_ok = RunProcessSync(&proc, agv::core::ProcessRunMode::kParallelLayers);
        Check(!parallel_ok && tool_a_p->runCount() == 1 && tool_b_p->runCount() == 1, "Parallel layers run all tools and aggregate failure");
    }

    void TestTopologySerializationRoundTrip()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("ser_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("ser_b", true);
        auto* tool_b_p = tool_b.get();
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_a_p->declareTestProperty("count", spec);
        tool_a_p->setPropertyInt("count", 42);
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* pi;
        pi = tool_a_p->sourcePin("out");
        Check(tool_b_p->connect("in", pi), "Pin connection before serialization");

        agv::core::Process src("ser_root");
        src.setAlias("serialized");
        src.appendTool(std::move(tool_a));
        src.appendTool(std::move(tool_b));
        const auto bytes = src.serializeToBytes();

        agv::core::ToolFactory factory;
        Check(
            factory.registerCreator(
                "test-tool",
                [](const std::string& iid){
                    return agv::core::MakeTool<TestTool>(iid, true);
                }
            ),
            "ToolFactory registers in-process creator"
        );

        agv::core::Process restored("ser_restored");
        Check(restored.loadBytes(bytes.data(), bytes.size(), &factory) == bytes.size(), "Process loads full topology frame");
        Check(restored.sizeOfTools() == 2, "Process rebuilds tools from clsid");

        agv::core::ToolPtr rebuilt_a = nullptr;
        agv::core::ToolPtr rebuilt_b = nullptr;
        for(auto it = restored.begin(); it != restored.end(); ++it){
            if((*it)->iid() == "ser_a"){
                rebuilt_a = it->get();
            }
            if((*it)->iid() == "ser_b"){
                rebuilt_b = it->get();
            }
        }
        Check(rebuilt_a != nullptr && rebuilt_b != nullptr, "Rebuilt tools keep their iids");
        Check(restored.aliasCopy() == "serialized", "Process alias survives round-trip");

        auto* test_b = dynamic_cast<TestTool*>(rebuilt_b);
        const auto* rebound_pin = test_b != nullptr ? test_b->sinkPin("in") : nullptr;
        const auto* source_pin = rebound_pin != nullptr ? rebound_pin->source() : nullptr;
        Check(source_pin != nullptr, "Input pin rebound to source after load");
        // 断言失败时不要解引用空指针，否则后续用例会被崩溃掩盖。
        Check(
            source_pin != nullptr && source_pin->desc().owner != nullptr && source_pin->desc().owner->iid() == "ser_a",
            "Connection points to rebuilt source"
        );

        const auto* test_a = dynamic_cast<TestTool*>(rebuilt_a);
        Check(test_a != nullptr && test_a->propertyInt("count").value_or(-1) == 42, "Property value survives round-trip");
    }

    // 在自己的工作线程里对自身调用 cancel(wait=true)：必须被识别为自等并直接返回。
    class CancelSelfTool : public agv::core::Tool
    {
    public:
        CancelSelfTool(const std::string& iid, agv::core::Engine* engine)
            : agv::core::Tool(iid),
              engine_(engine)
        {
        }
        std::string getClsGuid()const override{ return "cancel-self-tool"; }
        bool cancelled_self = false;

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            auto* process = hostProcess();
            if(engine_ != nullptr && process != nullptr){
                engine_->cancel(engine_->get(process), true);
                cancelled_self = true;
            }
            return true;
        }

    private:
        agv::core::Engine* engine_ = nullptr;
    };

    // 记录作用域里的引擎，用于验证异步执行会把引擎传给工具。
    class EngineProbeTool : public agv::core::Tool
    {
    public:
        explicit EngineProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
        }
        std::string getClsGuid()const override{ return "engine-probe-tool"; }
        agv::core::Engine* seen_engine = nullptr;

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override
        {
            seen_engine = scope.engine;
            return true;
        }
    };

    void TestSyncRunInjectsEngine()
    {
        agv::core::Engine engine(2);
        auto tool = std::make_unique<EngineProbeTool>("sync-probe");
        auto* tool_p = tool.get();
        auto process = std::make_shared<agv::core::Process>("sync-injected");
        process->appendTool(std::move(tool));
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(RunProcessSync(engine, process.get(), scope), "Async execution runs the process");
        Check(tool_p->seen_engine == &engine, "Async execution provides the engine to tools");
    }

    void TestParallelLayersUseEnginePool()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("pool-parallel");
        auto tool_a = std::make_unique<TestTool>("pool_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("pool_b", true);
        auto* tool_b_p = tool_b.get();
        process->appendTool(std::move(tool_a));
        process->appendTool(std::move(tool_b));
        agv::core::ExecutionScope scope;
        scope.engine = &engine;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        Check(RunProcessSync(engine, process.get(), scope, agv::core::ProcessRunMode::kParallelLayers), "Parallel layers run through the engine pool");
        Check(tool_a_p->runCount() == 1 && tool_b_p->runCount() == 1, "Engine pool executes each tool exactly once");
    }

    void TestCancelFromWorkingThreadDoesNotDeadlock()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("cancel-self");
        auto tool = std::make_unique<CancelSelfTool>("cancel-self-tool", &engine);
        auto* tool_p = tool.get();
        process->appendTool(std::move(tool));
        const agv::core::WkId wid = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Cancel-self work commits");
        const auto status = engine.wait(wid, std::chrono::seconds(2));
        Check(status == agv::core::Engine::WaitResult::kOk, "cancel(wait) inside the work's own thread does not deadlock");
        agv::core::WorkResult result;
        Check(engine.getResult(wid, &result) && result.cancelled, "Self-cancel is recorded in the work result");
        Check(tool_p->cancelled_self, "Tool observed the cancel call");
    }

    // 记录当前线程可见的 scope/engine；可选地在内部同步拉起一个子过程。
    class ScopeProbeTool : public agv::core::Tool
    {
    public:
        ScopeProbeTool(const std::string& iid, agv::core::ProcessPtr child)
            : agv::core::Tool(iid),
              child_(child)
        {
        }
        std::string getClsGuid()const override{ return "scope-probe-tool"; }
        agv::core::ExecutionScope* passed_scope = nullptr;
        agv::core::Engine* seen_engine = nullptr;
        bool seen_cancelled = false;

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override
        {
            passed_scope = &scope;
            seen_engine = scope.engine;
            seen_cancelled = scope.isCancelled();
            if(child_ != nullptr){
                if(seen_engine == nullptr){
                    return false;
                }
                if(!agv::core::process_run_control::RunChildInline(child_, scope)){
                    return false;
                }
            }
            return true;
        }

    private:
        agv::core::ProcessPtr child_ = nullptr;
    };

    // 慢工具：用于验证 cancel() 通过共享令牌传到正在执行的工具里。
    class SlowProbeTool : public agv::core::Tool
    {
    public:
        explicit SlowProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
        }
        std::string getClsGuid()const override{ return "slow-probe-tool"; }
        std::atomic_bool started{false};
        bool seen_cancelled = false;

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override
        {
            started.store(true);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            seen_cancelled = scope.isCancelled();
            return true;
        }
    };

    // 在自己的工作线程里异步提交子过程并等待：用于验证取消链的父子传播。
    class AsyncSpawnTool : public agv::core::Tool
    {
    public:
        AsyncSpawnTool(const std::string& iid, agv::core::Engine* engine, agv::core::ProcessPtr child)
            : agv::core::Tool(iid),
              engine_(engine),
              child_(child)
        {
        }
        std::string getClsGuid()const override{ return "async-spawn-tool"; }
        bool child_completed = false;

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override
        {
            auto* engine = scope.engine != nullptr ? scope.engine : engine_;
            if(engine == nullptr || child_ == nullptr){
                return false;
            }
            const auto wid = engine->commit(child_, agv::core::Engine::ResultCallback(), &scope);
            if(wid == agv::core::kNullId){
                return false;
            }
            child_completed = engine->wait(wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk;
            return child_completed;
        }

    private:
        agv::core::Engine* engine_ = nullptr;
        agv::core::ProcessPtr child_ = nullptr;
    };


    // 原子计数版：用于跨线程轮询子过程是否已执行。

    // 在执行线程内尝试修改宿主结构，验证执行期间被拒绝。
    class StructureEditProbeTool : public agv::core::Tool
    {
    public:
        explicit StructureEditProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
            declareProperty("ProbeValue", agv::core::DataSpec::SingleInt(), "Probe value", 7);
        }
        std::string getClsGuid()const override{ return "structure-edit-probe-tool"; }
        bool executing_seen = false;
        bool tool_edit_rejected = false;
        bool child_edit_rejected = false;
        bool clear_rejected = false;
        bool load_rejected = false;
        bool property_edit_rejected = false;

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            auto* process = hostProcess();
            if(process == nullptr){
                return false;
            }
            executing_seen = process->isExecuting();
            tool_edit_rejected = !process->appendTool(std::make_unique<TestTool>("late-tool", true));
            child_edit_rejected = !process->appendChild(std::make_shared<agv::core::Process>("late-child"));
            clear_rejected = !process->clearChildren();
            const agv::ByteBuffer frame = process->serializeToBytes();
            load_rejected = process->loadBytes(frame.data(), frame.size(), nullptr) == 0;
            property_edit_rejected = !setPropertyInt("ProbeValue", 99);
            return true;
        }
    };

    void TestStructureEditBlockedWhileExecuting()
    {
        agv::core::Engine engine(1);
        auto process = std::make_shared<agv::core::Process>("edit-guard");
        auto tool = std::make_unique<StructureEditProbeTool>("edit-guard-tool");
        auto* probe = tool.get();
        Check(process->appendTool(std::move(tool)), "Probe tool appended before run");
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(RunProcessSync(engine, process.get(), scope), "Guarded process runs");
        Check(probe->executing_seen, "isExecuting() is true during execution");
        Check(probe->tool_edit_rejected, "appendTool rejected while executing");
        Check(probe->child_edit_rejected, "appendChild rejected while executing");
        Check(probe->clear_rejected, "clearChildren rejected while executing");
        Check(probe->load_rejected, "loadBytes rejected while executing");
        Check(probe->property_edit_rejected, "Tool property edit rejected while executing");
        Check(probe->propertyInt("ProbeValue").value_or(-1) == 7, "Tool property keeps its value after rejected edit");
        Check(process->sizeOfTools() == 1, "Tool count unchanged after rejected edits");
        Check(process->sizeOfChildren() == 0, "Child count unchanged after rejected edits");
        Check(!process->isExecuting(), "Execution state cleared after completion");
        Check(process->appendTool(std::make_unique<TestTool>("after-run", true)), "Structure edit allowed after run");
        Check(probe->setPropertyInt("ProbeValue", 99), "Tool property edit allowed after run");
        Check(probe->propertyInt("ProbeValue").value_or(-1) == 99, "Tool property updated after run");
    }

    void TestConcurrentStructureEdits()
    {
        agv::core::Process process("concurrent-edits");
        constexpr int kThreadCount = 4;
        constexpr int kToolsPerThread = 25;
        std::vector<std::thread> workers;
        workers.reserve(kThreadCount);
        for(int t = 0; t < kThreadCount; ++t){
            workers.emplace_back([&process, t](){
                for(int i = 0; i < kToolsPerThread; ++i){
                    process.appendTool(std::make_unique<TestTool>("ct-" + std::to_string(t) + "-" + std::to_string(i), true));
                }
            });
        }
        for(auto& worker : workers){
            worker.join();
        }
        Check(static_cast<int>(process.sizeOfTools()) == kThreadCount * kToolsPerThread, "Concurrent appendTool calls are serialized");
    }

    void TestWorkHandleOutlivesResultTable()
    {
        agv::core::Engine engine(1, 2);
        auto process = std::make_shared<agv::core::Process>("handle-proc");
        process->appendTool(std::make_unique<TestTool>("handle-tool", true));
        agv::core::WorkHandle first_handle;
        agv::core::WkId first_id = agv::core::kNullId;
        for(int i = 0; i < 3; ++i){
            auto handle = engine.commitWithResult(process.get());
            Check(handle.isValid(), "Work handle is valid");
            Check(handle.result.wait_for(std::chrono::seconds(2)) == std::future_status::ready, "Work handle result becomes ready");
            Check(handle.result.get().success, "Work handle reports success");
            Check(engine.wait(handle.work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Work completes");
            if(i == 0){
                first_handle = handle;
                first_id = handle.work_id;
            }
        }
        agv::core::WorkResult result;
        Check(!engine.getResult(first_id, &result), "Evicted result is no longer in the result table");
        Check(engine.wait(first_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kNotFound, "Evicted work waits as not found");
        Check(first_handle.result.get().success, "Work handle retains result after table eviction");
    }

    void TestProcessTreeInvariants()
    {
        auto root = std::make_shared<agv::core::Process>("tree-root");
        auto child = std::make_shared<agv::core::Process>("tree-child");
        auto grandchild = std::make_shared<agv::core::Process>("tree-grandchild");
        auto other_root = std::make_shared<agv::core::Process>("tree-other-root");
        Check(!root->appendChild(root), "Process rejects appending itself as child");
        Check(root->appendChild(child), "Process accepts a child without parent");
        Check(!root->appendChild(child), "Process rejects duplicate child");
        Check(!other_root->appendChild(child), "Process rejects a child that already has a parent");
        Check(child->parent() == root.get(), "Child keeps its original parent");
        Check(child->appendChild(grandchild), "Process accepts a grandchild");
        Check(!grandchild->appendChild(root), "Process rejects an ancestor as child (cycle)");
        Check(!root->appendChild(grandchild), "Process rejects a grandchild that already has a parent");
        Check(root->removeChild("tree-child"), "Process removes its child");
        Check(child->parent() == nullptr, "Removed child loses its parent");
        Check(other_root->appendChild(child), "Removed child can be attached to another root");
        Check(other_root->clearChildren(), "Process clears its children");
        Check(child->parent() == nullptr, "Cleared child loses its parent");
    }

    void TestRunningChildCannotBeRemoved()
    {
        agv::core::Engine engine(1);
        auto root = std::make_shared<agv::core::Process>("running-root");
        auto child = std::make_shared<agv::core::Process>("running-child");
        auto slow = std::make_unique<SlowProbeTool>("running-child-slow");
        auto* slow_p = slow.get();
        Check(child->appendTool(std::move(slow)), "Running child probe tool appended");
        Check(root->appendChild(child), "Running child attached to root");
        const auto work_id = engine.commit(child.get(), agv::core::Engine::ResultCallback());
        Check(work_id != agv::core::kNullId, "Running child committed");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while(!slow_p->started.load() && std::chrono::steady_clock::now() < deadline){
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        Check(slow_p->started.load(), "Child is executing");
        Check(!root->removeChild("running-child"), "removeChild rejects a running child");
        Check(!root->clearChildren(), "clearChildren rejects while a child is running");
        Check(child->parent() == root.get(), "Running child keeps its parent");
        Check(engine.wait(work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Running child completes");
        Check(root->removeChild("running-child"), "Child can be removed after it stops");
    }

    void TestProcessRejectsConcurrentEngines()
    {
        agv::core::Engine first(1);
        agv::core::Engine second(1);
        auto process = std::make_shared<agv::core::Process>("cross-engine");
        auto slow = std::make_unique<SlowProbeTool>("cross-engine-slow");
        auto* slow_p = slow.get();
        Check(process->appendTool(std::move(slow)), "Cross-engine probe tool appended");
        const auto first_id = first.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(first_id != agv::core::kNullId, "First engine commits the process");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while(!slow_p->started.load() && std::chrono::steady_clock::now() < deadline){
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        Check(slow_p->started.load(), "Process is executing in the first engine");
        const auto blocked_id = second.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(blocked_id == agv::core::kNullId, "Second engine rejects a process running in another engine");
        Check(first.wait(first_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "First engine completes the process");
        const auto second_id = second.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(second_id != agv::core::kNullId, "Second engine commits after the first finishes");
        Check(second.wait(second_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Second engine completes the process");
    }

    agv::core::PropertyValue IntDefault(int v)
    {
        agv::core::PropertyValue value;
        value.type = agv::core::DataType::kInt;
        value.int_value = v;
        return value;
    }




    void TestDefaultRunUsesTopologicalOrder()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        std::vector<std::string> order;
        std::mutex order_mutex;
        auto sink = std::make_unique<TestTool>("sink", true);
        auto* sink_p = sink.get();
        auto source = std::make_unique<TestTool>("source", true);
        auto* source_p = source.get();
        source_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        sink_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        source_p->setOrderLog(&order, &order_mutex);
        sink_p->setOrderLog(&order, &order_mutex);
        agv::core::SourcePin* pi;
        pi = source_p->sourcePin("out");
        Check(sink_p->connect("in", pi), "Reverse-order graph connection established");
        agv::core::Process process("topo-default");
        process.appendTool(std::move(sink)); // 故意先入列消费者
        process.appendTool(std::move(source));
        Check(RunProcessSync(&process), "Default run executes a reverse-ordered graph");
        const std::vector<std::string> expected{"source", "sink"};
        Check(order == expected, "Default run reorders tools by dataflow dependency");
    }

    void TestDefaultRunKeepsConfiguredOrderForIndependentTools()
    {
        std::vector<std::string> order;
        std::mutex order_mutex;
        auto first = std::make_unique<TestTool>("first", true);
        auto* first_p = first.get();
        auto second = std::make_unique<TestTool>("second", true);
        auto* second_p = second.get();
        auto third = std::make_unique<TestTool>("third", true);
        auto* third_p = third.get();
        const std::vector<TestTool*> tools{first_p, second_p, third_p};
        for(auto* tool : tools){
            tool->setOrderLog(&order, &order_mutex);
        }
        agv::core::Process process("independent");
        process.appendTool(std::move(second));
        process.appendTool(std::move(third));
        process.appendTool(std::move(first));
        Check(RunProcessSync(&process), "Default run executes independent tools");
        const std::vector<std::string> expected{"second", "third", "first"};
        Check(order == expected, "Independent tools keep configuration order");
    }

    void TestDefaultRunRejectsCycle()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("cycle_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("cycle_b", true);
        auto* tool_b_p = tool_b.get();
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_a_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_b_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* pa;
        pa = tool_a_p->sourcePin("out");
        Check(tool_b_p->connect("in", pa), "Cycle edge b<-a established");
        agv::core::SourcePin* pb;
        pb = tool_b_p->sourcePin("out");
        Check(tool_a_p->connect("in", pb), "Cycle edge a<-b established");
        agv::core::Process process("cycle-default");
        process.appendTool(std::move(tool_a));
        process.appendTool(std::move(tool_b));
        Check(!RunProcessSync(&process), "Default run rejects a cyclic graph");
        Check(tool_a_p->runCount() == 0 && tool_b_p->runCount() == 0, "No tool runs when the plan is rejected");
    }

    void TestPlanInvalidatedByNewConnection()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        std::vector<std::string> order;
        std::mutex order_mutex;
        auto source = std::make_unique<TestTool>("late_source", true);
        auto* source_p = source.get();
        auto sink = std::make_unique<TestTool>("early_sink", true);
        auto* sink_p = sink.get();
        source_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        // 输入设为 optional：未连接时也能先跑一次，便于验证"连接后计划失效"。
        sink_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec, true));
        source_p->setOrderLog(&order, &order_mutex);
        sink_p->setOrderLog(&order, &order_mutex);
        agv::core::Process process("plan-invalidate");
        process.appendTool(std::move(sink));
        process.appendTool(std::move(source));
        Check(RunProcessSync(&process), "First run without connection executes");
        Check(order == std::vector<std::string>({"early_sink", "late_source"}), "No dependency keeps configuration order");
        agv::core::SourcePin* pi;
        pi = source_p->sourcePin("out");
        Check(sink_p->connect("in", pi), "Connection added after first run");
        order.clear();
        Check(RunProcessSync(&process), "Second run after topology change executes");
        Check(order == std::vector<std::string>({"late_source", "early_sink"}), "New connection invalidates the cached plan");
    }

    void TestRunInConfiguredOrderKeepsLegacySemantics()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("legacy_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("legacy_b", true);
        auto* tool_b_p = tool_b.get();
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_a_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_b_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* pa;
        pa = tool_a_p->sourcePin("out");
        tool_b_p->connect("in", pa);
        agv::core::SourcePin* pb;
        pb = tool_b_p->sourcePin("out");
        tool_a_p->connect("in", pb);
        agv::core::Process process("configured-order");
        process.appendTool(std::move(tool_a));
        process.appendTool(std::move(tool_b));
        // 旧语义逃生口：不建图、不判环，按配置顺序执行（即便图里有环）。
        Check(RunProcessSync(&process, agv::core::ProcessRunMode::kConfiguredOrder), "Configured-order entry ignores cycles");
        Check(tool_a_p->runCount() == 1 && tool_b_p->runCount() == 1, "Configured-order entry runs every tool once");
    }

    // 轮询等待某个原子标志，避免用固定 sleep 猜测线程启动时机。
    bool WaitUntil(const std::atomic_bool& flag, std::chrono::milliseconds timeout)
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while(!flag.load()){
            if(std::chrono::steady_clock::now() >= deadline){
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return true;
    }

    void TestScopeAbortStopsRun()
    {
        auto process = std::make_shared<agv::core::Process>("scope-abort");
        auto tool = std::make_unique<TestTool>("scope-abort-tool", true);
        auto* tool_p = tool.get();
        process->appendTool(std::move(tool));
        agv::core::Engine engine(1);
        agv::core::ExecutionScope scope;
        scope.engine = &engine;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        scope.abort->cancel();
        Check(!RunProcessSync(engine, process.get(), scope), "Cancelled scope refuses to run");
        Check(tool_p->runCount() == 0, "Cancelled scope runs no tool");
    }

    void TestScopeDeadlineStopsRun()
    {
        auto process = std::make_shared<agv::core::Process>("scope-deadline");
        auto tool = std::make_unique<TestTool>("scope-deadline-tool", true);
        auto* tool_p = tool.get();
        process->appendTool(std::move(tool));
        agv::core::Engine engine(1);
        agv::core::ExecutionScope scope;
        scope.engine = &engine;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        scope.has_deadline = true;
        scope.deadline = std::chrono::steady_clock::now() - std::chrono::milliseconds(1);
        Check(!RunProcessSync(engine, process.get(), scope), "Expired scope refuses to run");
        Check(tool_p->runCount() == 0, "Expired scope runs no tool");
    }

    void TestEngineVisibleInTool()
    {
        agv::core::Engine engine(2);
        auto tool = std::make_unique<ScopeProbeTool>("probe", nullptr);
        auto* tool_p = tool.get();
        auto process = std::make_shared<agv::core::Process>("probe-process");
        process->appendTool(std::move(tool));
        const auto wid = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Probe work commits");
        Check(engine.wait(wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Probe work completes");
        Check(tool_p->seen_engine == &engine, "Tool sees the engine through the execution scope");
        Check(tool_p->passed_scope != nullptr, "Tool receives a bound execution scope");
        Check(!tool_p->seen_cancelled, "Scope is not cancelled during a normal run");
    }

    void TestSyncChildInheritsScope()
    {
        agv::core::Engine engine(2);
        auto child_tool = std::make_unique<ScopeProbeTool>("child-probe", nullptr);
        auto* child_tool_p = child_tool.get();
        auto child = std::make_shared<agv::core::Process>("child-process");
        child->appendTool(std::move(child_tool));
        auto parent_tool = std::make_unique<ScopeProbeTool>("parent-probe", child.get());
        auto* parent_tool_p = parent_tool.get();
        auto parent = std::make_shared<agv::core::Process>("parent-process");
        parent->appendTool(std::move(parent_tool));
        const auto wid = engine.commit(parent.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Parent work commits");
        Check(engine.wait(wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Parent work with a synchronous child completes");
        Check(
            child_tool_p->passed_scope == parent_tool_p->passed_scope && child_tool_p->seen_engine == &engine,
            "Synchronously-run child inherits the parent execution scope"
        );
    }

    void TestCancelPropagatesThroughScope()
    {
        agv::core::Engine engine(2);
        auto tool = std::make_unique<SlowProbeTool>("slow-probe");
        auto* tool_p = tool.get();
        auto process = std::make_shared<agv::core::Process>("slow-process");
        process->appendTool(std::move(tool));
        const auto wid = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Slow work commits");
        Check(WaitUntil(tool_p->started, std::chrono::seconds(1)), "Slow work starts before cancel");
        engine.cancel(wid, false);
        Check(engine.wait(wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk, "Slow work still completes after cancel");
        Check(tool_p->seen_cancelled, "cancel() reaches the running tool through the shared abort token");
    }

    void TestEngineRejectsCycleBeforeCommit()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("cycle-process");
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool_a = std::make_unique<TestTool>("proc_cycle_a", true);
        auto* tool_a_p = tool_a.get();
        auto tool_b = std::make_unique<TestTool>("proc_cycle_b", true);
        auto* tool_b_p = tool_b.get();
        tool_a_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_a_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_b_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_b_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        agv::core::SourcePin* pa;
        pa = tool_a_p->sourcePin("out");
        tool_b_p->connect("in", pa);
        agv::core::SourcePin* pb;
        pb = tool_b_p->sourcePin("out");
        tool_a_p->connect("in", pb);
        process->appendTool(std::move(tool_a));
        process->appendTool(std::move(tool_b));
        const auto work_id = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(work_id != agv::core::kNullId, "Engine accepts the work submission");
        Check(engine.wait(work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Cyclic work completes as failure");
        agv::core::WorkResult result;
        Check(engine.getResult(work_id, &result) && !result.success, "Engine marks a cyclic graph as failed");
        Check(tool_a_p->runCount() == 0 && tool_b_p->runCount() == 0, "No tool runs when the plan fails to compile");
    }


    // 失败时间戳探针：验证默认 interval=0 的失败循环有退避且仍继续运行。
    class FailingTimestampProbeTool : public agv::core::Tool
    {
    public:
        explicit FailingTimestampProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
        }
        std::string getClsGuid()const override{ return "failing-timestamp-probe-tool"; }
        std::atomic<int> calls{0};
        std::atomic<int64_t> first_ns{0};
        std::atomic<int64_t> last_ns{0};

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            if(calls.fetch_add(1) == 0){
                first_ns.store(now);
            }
            last_ns.store(now);
            return false;
        }
    };

    void TestEngineLoopFailureBackoff()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("loop-fail-backoff-proc");
        auto tool = std::make_unique<FailingTimestampProbeTool>("loop-fail-backoff-tool");
        auto* tool_p = tool.get();
        Check(process->appendTool(std::move(tool)), "Failure backoff probe tool appended");
        agv::core::LoopOptions options;
        options.max_cycles = 3;
        Check(engine.startLoop(process.get(), options), "Failing loop starts");
        Check(engine.waitLoop(process.get(), std::chrono::seconds(3)), "Failing loop ends after max cycles");
        Check(tool_p->calls.load() == 3, "Failing loop continues to max cycles by default");
        const auto first = tool_p->first_ns.load();
        const auto last = tool_p->last_ns.load();
        const auto threshold = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::milliseconds(15)).count();
        Check(last - first >= threshold, "Zero-interval failing loop backs off between cycles");
        engine.stopLoop(process.get());
    }

    void TestEngineLoopRunsMaxCycles()
    {
        auto counter = std::make_shared<int>(0);
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("loop-proc");
        process->appendTool(std::make_unique<CountingTool>("loop-count", counter));
        agv::core::LoopOptions options;
        options.max_cycles = 3;
        Check(engine.startLoop(process.get(), options), "Engine starts loop");
        Check(engine.isLooping(process.get()), "Loop reports running");
        Check(engine.waitLoop(process.get(), std::chrono::seconds(3)), "Loop finishes after max cycles");
        Check(!engine.isLooping(process.get()), "Loop stops when cycles are exhausted");
        Check(*counter == 3, "Loop runs the process max_cycles times");
        engine.stopLoop(process.get());
    }

    void TestEngineLoopStopsOnRequest()
    {
        auto counter = std::make_shared<int>(0);
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("loop-stop-proc");
        process->appendTool(std::make_unique<CountingTool>("loop-stop-count", counter));
        agv::core::LoopOptions options;
        Check(engine.startLoop(process.get(), options), "Engine starts infinite loop");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        engine.stopLoop(process.get());
        Check(!engine.isLooping(process.get()), "stopLoop() ends the infinite loop");
        const int frozen = *counter;
        Check(frozen > 0, "Infinite loop ran at least one cycle");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        Check(*counter == frozen, "No extra cycles run after stopLoop()");
    }

    void TestAsyncChildCancelledWithParent()
    {
        agv::core::Engine engine(3);
        auto child_tool = std::make_unique<SlowProbeTool>("async-child-slow");
        auto* child_tool_p = child_tool.get();
        auto child = std::make_shared<agv::core::Process>("async-child");
        child->appendTool(std::move(child_tool));
        auto spawn = std::make_unique<AsyncSpawnTool>("async-spawn", &engine, child.get());
        auto parent = std::make_shared<agv::core::Process>("async-parent");
        parent->appendTool(std::move(spawn));
        const auto wid = engine.commit(parent.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Parent with an async child commits");
        Check(WaitUntil(child_tool_p->started, std::chrono::seconds(2)), "Async child starts before cancel");
        engine.cancel(wid, false);
        Check(engine.wait(wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk, "Parent completes after cancel");
        Check(child_tool_p->seen_cancelled, "Async child inherits the parent abort chain");
    }

    void TestSealedPinLayoutRejectsNewPin()
    {
        auto tool = std::make_unique<TestTool>("sealed", true);
        auto* tool_p = tool.get();
        tool_p->sealPinLayout();
        tool_p->addTestSourcePin("extra", std::make_shared<agv::core::SourcePin>(agv::core::DataSpec::SingleInt()));
        Check(tool_p->sourcePin("extra") == nullptr, "Sealed layout rejects adding a new pin");
    }

    void TestFrameWithUndeclaredPinRejected()
    {
        auto source = std::make_unique<TestTool>("source", true);
        auto* source_p = source.get();
        source_p->addTestSourcePin("extra", std::make_shared<agv::core::SourcePin>(agv::core::DataSpec::SingleInt()));
        const auto frame = source_p->serializeToBytes();
        auto target = std::make_unique<TestTool>("target", true);
        auto* target_p = target.get();
        Check(target_p->loadBytes(frame.data(), frame.size()) == 0, "Frame with an undeclared pin is rejected");
    }

    void TestSinkPinFallbackValue()
    {
        agv::core::SinkPin pin(agv::core::DataSpec::SingleInt(), true);
        pin.setDefaultValue(IntDefault(42));
        Check(pin.hasFallback() && pin.hasValue(), "SinkPin records a fallback default");
        Check(pin.dataBuffer().getIntValue(0).value_or(-1) == 42, "Unbound optional input reads its fallback");

        agv::core::SourcePin source(agv::core::DataSpec::SingleInt());
        source.mutableDataBuffer().setIntValue(7);
        agv::core::SourcePin* pi;
        pi = &source;
        pin.bind(pi, "out");
        Check(pin.dataBuffer().getIntValue(0).value_or(-1) == 7, "Bound input reads the source, not the fallback");
    }

    void TestDeclareSinkPinsWithDefault()
    {
        auto tool = std::make_unique<TestTool>("cfg-tool", true);
        auto* tool_p = tool.get();
        Check(
            tool_p->declareTestSinkPins({{"cfg", agv::core::DataSpec::SingleInt(), "cfg", true, IntDefault(9)}}),
            "declareSinkPins accepts a fallback default"
        );
        const auto* pin = tool_p->sinkPin("cfg");
        Check(
            pin != nullptr && pin->hasFallback() && pin->dataBuffer().getIntValue(0).value_or(-1) == 9,
            "Declared fallback is readable before binding"
        );
    }

    void TestTopologyCodecDirectUse()
    {
        const auto spec = agv::core::DataSpec::SingleInt();
        auto tool = std::make_unique<TestTool>("codec-tool", true);
        auto* tool_p = tool.get();
        tool_p->addTestSourcePin("out", std::make_shared<agv::core::SourcePin>(spec));
        tool_p->declareTestProperty("gain", spec, 5);

        const auto bytes = agv::core::TopologyCodec::Write(*tool);
        TestTool restored("codec-restored", true);
        const auto used = agv::core::TopologyCodec::Read(bytes.data(), bytes.size(), restored, nullptr);
        Check(used == bytes.size(), "TopologyCodec writes and reads a tool directly");
        const agv::core::Tool& restored_ref = restored;
        Check(restored_ref.getSourcePin("out") != nullptr && restored.propertyInt("gain").value_or(-1) == 5, "TopologyCodec restores pins and properties");
        // 领域对象上的序列化接口只是门面，输出必须与编解码器逐字节一致。
        Check(tool_p->serializeToBytes() == bytes, "Domain facade and codec produce identical frames");
    }

    void TestLegacyPropPinFrameMigration()
    {
        // 手工构造 v1 工具帧：属性写在旧 kProp 引脚记录里（记录类型 2，带载荷）。
        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "test-tool");
        agv::core::detail::WriteString(payload, "legacy");
        agv::core::detail::WriteString(payload, "legacy");
        agv::core::detail::WriteU32(payload, 1);
        agv::core::detail::WriteString(payload, "gain");
        agv::core::detail::WriteU8(payload, agv::core::detail::kPinRecordLegacyProperty);
        const auto spec_bytes = agv::core::DataSpec::SingleInt().serializeToBytes();
        agv::core::detail::WriteBytes(payload, spec_bytes.data(), spec_bytes.size());
        agv::core::detail::WriteString(payload, "gain-alias");
        agv::core::detail::WriteU8(payload, 0);
        agv::core::detail::WriteU8(payload, 0);
        agv::core::DataBuffer value(agv::core::DataSpec::SingleInt());
        value.setIntValue(7);
        const auto value_bytes = value.serializeToBytes();
        agv::core::detail::WriteBytes(payload, value_bytes.data(), value_bytes.size());
        agv::core::detail::WriteU32(payload, 0);
        agv::core::detail::WriteU32(payload, agv::core::detail::kChildProcessSegmentMagic);
        agv::core::detail::WriteU8(payload, 0);

        agv::ByteBuffer frame;
        agv::core::detail::WriteU32(frame, agv::core::detail::kToolFrameMagic);
        agv::core::detail::WriteU32(frame, agv::core::detail::kTopologyMinVersion);
        agv::core::detail::WriteU32(frame, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());

        auto tool = std::make_unique<TestTool>("legacy", true);
        auto* tool_p = tool.get();
        Check(tool_p->loadBytes(frame.data(), frame.size()) == frame.size(), "Legacy v1 tool frame loads");
        Check(tool_p->propertyInt("gain").value_or(-1) == 7, "Legacy property pin record migrates to property");
        bool has_gain_pin = false;
        for(const auto& pin : tool_p->pinMetadata()){
            has_gain_pin = has_gain_pin || pin.key == "gain";
        }
        Check(!has_gain_pin, "Legacy frame produces no property pin");
        const auto* desc = tool_p->propertyDesc("gain");
        Check(desc != nullptr && desc->alias == "gain-alias", "Legacy property alias survives migration");
    }

    void TestTopologyFrameReadsV2Format()
    {
        // 手工构造 v2 工具帧：引脚记录仍带“长度=0”的载荷槽，属性段为空。
        // v3 已移除载荷槽，因此版本号决定记录布局，不能靠改版本字节来伪造旧帧。
        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "test-tool");
        agv::core::detail::WriteString(payload, "v2-tool");
        agv::core::detail::WriteString(payload, "v2-tool");
        agv::core::detail::WriteU32(payload, 1);
        agv::core::detail::WriteString(payload, "out");
        agv::core::detail::WriteU8(payload, agv::core::detail::kPinRecordOutput);
        const auto spec_bytes = agv::core::DataSpec::SingleInt().serializeToBytes();
        agv::core::detail::WriteBytes(payload, spec_bytes.data(), spec_bytes.size());
        agv::core::detail::WriteString(payload, "out-alias");
        agv::core::detail::WriteU8(payload, 0);
        agv::core::detail::WriteU8(payload, 0);
        agv::core::detail::WriteU32(payload, 0); // v2 的空载荷槽
        agv::core::detail::WriteU32(payload, 0); // link_count
        agv::core::detail::WriteU32(payload, agv::core::detail::kPropertySegmentMagic);
        agv::core::detail::WriteU32(payload, 0);
        agv::core::detail::WriteU32(payload, agv::core::detail::kChildProcessSegmentMagic);
        agv::core::detail::WriteU8(payload, 0);

        agv::ByteBuffer frame;
        agv::core::detail::WriteU32(frame, agv::core::detail::kToolFrameMagic);
        agv::core::detail::WriteU32(frame, 2);
        agv::core::detail::WriteU32(frame, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());

        auto tool = std::make_unique<TestTool>("v2-tool", true);
        auto* tool_p = tool.get();
        Check(tool_p->loadBytes(frame.data(), frame.size()) == frame.size(), "v2 tool frame still loads");
        auto* out_pin = tool_p->sourcePin("out");
        Check(out_pin != nullptr && out_pin->desc().alias == "out-alias", "v2 pin metadata survives load");
    }

    void TestProjectTopologyRoundTrip()
    {
        // 工程 = 根 Process 树：流程是根节点的子过程。
        agv::core::Process src("project_root");
        auto flow = std::make_shared<agv::core::Process>("sol_proc");
        flow->setAlias("demo");
        flow->appendTool(std::make_unique<TestTool>("sol_tool", true));
        src.appendChild(flow);
        const auto bytes = src.serializeToBytes();

        agv::core::ToolFactory factory;
        factory.registerCreator(
            "test-tool",
            [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }
        );
        agv::core::Process restored("restored");
        Check(restored.loadBytes(bytes.data(), bytes.size(), &factory) == bytes.size(), "Project loads topology frame");
        Check(restored.sizeOfChildren() == 1, "Project restores flow count");
        const auto* loaded_proc = restored.findChild("sol_proc", false);
        Check(loaded_proc != nullptr && loaded_proc->alias() == "demo", "Flow identity survives round-trip");
        Check(loaded_proc != nullptr && loaded_proc->sizeOfTools() == 1, "Flow tool rebuilt");
    }

    void TestChildProcessTreeRoundTrip()
    {
        // 方案 B：子图由 Process 直接拥有，工具只作为其中的节点。
        auto root = std::make_shared<agv::core::Process>("tree_root");
        root->appendTool(std::make_unique<TestTool>("tree_parent", true));

        auto child_process = std::make_shared<agv::core::Process>("tree_child");
        child_process->setAlias("child-alias");
        child_process->appendTool(std::make_unique<TestTool>("tree_child_tool", true));

        auto grandchild = std::make_shared<agv::core::Process>("tree_grandchild");
        grandchild->appendTool(std::make_unique<TestTool>("tree_grandchild_tool", true));

        child_process->appendChild(grandchild);
        root->appendChild(child_process);

        const auto bytes = root->serializeToBytes();
        Check(!bytes.empty(), "Root process with nested tree serializes");

        agv::core::ToolFactory factory;
        factory.registerCreator(
            "test-tool",
            [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }
        );
        agv::core::Process restored("tree_restored");
        Check(restored.loadBytes(bytes.data(), bytes.size(), &factory) == bytes.size(), "Nested tree frame loads");
        Check(restored.sizeOfTools() == 1, "Root tool rebuilt");
        Check(restored.sizeOfChildren() == 1, "Child process rebuilt");
        if(restored.sizeOfChildren() != 1){
            return;
        }
        const auto* rebuilt_child = restored.child().front().get();
        Check(rebuilt_child->iid() == "tree_child", "Child process identity survives");
        Check(rebuilt_child->alias() == "child-alias", "Child process alias survives");
        Check(rebuilt_child->parent() == &restored, "Child process parent back-pointer correct");
        Check(rebuilt_child->sizeOfTools() == 1, "Child process tool rebuilt");
        Check(rebuilt_child->sizeOfChildren() == 1, "Grandchild process rebuilt");
        if(rebuilt_child->sizeOfChildren() != 1){
            return;
        }
        const auto* rebuilt_grandchild = rebuilt_child->child().front().get();
        Check(rebuilt_grandchild->iid() == "tree_grandchild", "Grandchild identity survives two-level nesting");
        Check(rebuilt_grandchild->sizeOfTools() == 1, "Grandchild tool rebuilt");
    }

    void TestLegacyChildSegmentWithActiveIid()
    {
        // v5 进程帧的子过程段带 active_iid；v6 读取端必须消费后丢弃，子图仍能恢复。
        agv::ByteBuffer child_payload;
        agv::core::detail::WriteString(child_payload, "legacy_child");
        agv::core::detail::WriteString(child_payload, "legacy");
        agv::core::detail::WriteU32(child_payload, 0);
        agv::core::detail::WriteU32(child_payload, agv::core::detail::kChildProcessSegmentMagic);
        agv::core::detail::WriteU8(child_payload, 0);
        agv::ByteBuffer child_frame;
        agv::core::detail::WriteU32(child_frame, agv::core::detail::kProcessFrameMagic);
        agv::core::detail::WriteU32(child_frame, 5);
        agv::core::detail::WriteU32(child_frame, static_cast<uint32_t>(child_payload.size()));
        child_frame.insert(child_frame.end(), child_payload.begin(), child_payload.end());

        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "legacy_root");
        agv::core::detail::WriteString(payload, "root");
        agv::core::detail::WriteU32(payload, 0);
        agv::core::detail::WriteU32(payload, agv::core::detail::kChildProcessSegmentMagic);
        agv::core::detail::WriteU8(payload, 1);
        agv::core::detail::WriteString(payload, "legacy_child");
        agv::core::detail::WriteU32(payload, 1);
        agv::core::detail::WriteBytes(payload, child_frame.data(), child_frame.size());
        agv::ByteBuffer frame;
        agv::core::detail::WriteU32(frame, agv::core::detail::kProcessFrameMagic);
        agv::core::detail::WriteU32(frame, 5);
        agv::core::detail::WriteU32(frame, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());

        agv::core::Process restored("legacy_restored");
        Check(restored.loadBytes(frame.data(), frame.size()) == frame.size(), "Legacy v5 child segment loads");
        Check(restored.sizeOfChildren() == 1, "Legacy v5 child process rebuilt");
    }

    void TestChildProcessTreeDepthLimit()
    {
        // 自底向上构造超过深度上限的 Process 子图链，序列化应返回空帧拒绝生成不可加载文件。
        auto leaf = std::make_shared<agv::core::Process>("depth_leaf");
        leaf->appendTool(std::make_unique<TestTool>("depth_leaf_tool", true));
        auto current = leaf;
        for(int i = 0; i < agv::core::detail::kMaxTreeDepth + 2; ++i){
            auto proc = std::make_shared<agv::core::Process>("depth_proc_" + std::to_string(i));
            proc->appendTool(std::make_unique<TestTool>("depth_tool_" + std::to_string(i), true));
            proc->appendChild(current);
            current = proc;
        }
        Check(current->serializeToBytes().empty(), "Over-deep child tree is rejected on serialize");
    }

    void TestTopologyFrameRejectsMalformed()
    {
        agv::core::Process root("reject_root");
        agv::ByteBuffer truncated(8, agv::Byte{0});
        Check(root.loadBytes(truncated.data(), truncated.size(), nullptr) == 0, "Frame rejects truncated header");

        auto bytes = root.serializeToBytes();
        bytes[4] = agv::Byte{99}; // 版本字段低字节
        Check(root.loadBytes(bytes.data(), bytes.size(), nullptr) == 0, "Frame rejects unsupported version");
        bytes[4] = agv::Byte{1};
        bytes[0] = agv::Byte{0}; // 魔数字段低字节
        Check(root.loadBytes(bytes.data(), bytes.size(), nullptr) == 0, "Frame rejects bad magic");
    }

    void TestPortableFrameHeaderAndEndian()
    {
        // 已知整数的载荷字节必须按小端排列，帧头携带可识别的魔数与版本。
        agv::ArrayX<int, 2> src = {0x01020304, -2};
        auto bytes = src.serializeToBytes();
        Check(bytes.size() == agv::detail::kPortableHeaderSize + 2 * sizeof(int), "ArrayX frame uses fixed 12-byte header");
        const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
        const bool magic_ok = p[0] == 0x41 && p[1] == 0x52 && p[2] == 0x52 && p[3] == 0x58;
        const bool version_ok = p[4] == 1 && p[5] == 0 && p[6] == 0 && p[7] == 0;
        const bool little_ok = p[12] == 0x04 && p[13] == 0x03 && p[14] == 0x02 && p[15] == 0x01;
        Check(magic_ok && version_ok && little_ok, "ArrayX frame stores little-endian payload");
    }

    void TestPortableScalarArrayRoundTrip()
    {
        const int src_ints[4] = {1, -2, 0x01020304, 0};
        agv::ByteBuffer ints;
        agv::detail::WriteScalarArray(ints, src_ints, 4);
        const auto* int_bytes = reinterpret_cast<const unsigned char*>(ints.data());
        const bool int_little = ints.size() == sizeof(src_ints)
            && int_bytes[8] == 0x04 && int_bytes[9] == 0x03 && int_bytes[10] == 0x02 && int_bytes[11] == 0x01;
        agv::ConsBytePtr int_cur = ints.data();
        size_t int_left = ints.size();
        int decoded_ints[4] = {};
        const bool int_ok = agv::detail::ReadScalarArray(int_cur, int_left, decoded_ints, 4);
        Check(int_little && int_ok && int_left == 0 && int_cur == ints.data() + ints.size()
                && decoded_ints[0] == 1 && decoded_ints[1] == -2 && decoded_ints[2] == 0x01020304,
            "ReadScalarArray round-trips int arrays in little-endian order");

        const float src_floats[2] = {1.5f, -2.25f};
        agv::ByteBuffer floats;
        agv::detail::WriteScalarArray(floats, src_floats, 2);
        agv::ConsBytePtr float_cur = floats.data();
        size_t float_left = floats.size();
        float decoded_floats[2] = {};
        const bool float_ok = agv::detail::ReadScalarArray(float_cur, float_left, decoded_floats, 2);
        Check(float_ok && float_left == 0 && decoded_floats[0] == 1.5f && decoded_floats[1] == -2.25f,
            "ReadScalarArray round-trips float arrays");

        const bool src_bools[3] = {true, false, true};
        agv::ByteBuffer bools;
        agv::detail::WriteScalarArray(bools, src_bools, 3);
        const bool bool_canonical = bools.size() == 3
            && static_cast<unsigned char>(bools[0]) == 1
            && static_cast<unsigned char>(bools[1]) == 0
            && static_cast<unsigned char>(bools[2]) == 1;
        bool decoded_bools[3] = {};
        agv::ConsBytePtr bool_cur = bools.data();
        size_t bool_left = bools.size();
        const bool bool_ok = agv::detail::ReadScalarArray(bool_cur, bool_left, decoded_bools, 3);
        Check(bool_canonical && bool_ok && decoded_bools[0] && !decoded_bools[1] && decoded_bools[2],
            "ReadScalarArray round-trips bool arrays canonically");

        agv::ConsBytePtr short_cur = ints.data();
        size_t short_left = ints.size() - 1;
        int partial[4] = {};
        const auto before_cur = short_cur;
        const auto before_left = short_left;
        Check(!agv::detail::ReadScalarArray(short_cur, short_left, partial, 4)
                && short_cur == before_cur && short_left == before_left,
            "ReadScalarArray rejects a short buffer without changing its cursor");
    }

    void TestPortableFrameRejectsCorruption()
    {
        agv::ByteBuffer bytes;
        agv::detail::WriteString(bytes, "agile-vision");

        auto bad_magic = bytes;
        bad_magic[0] = agv::Byte{0};
        std::string decoded;
        Check(agv::detail::ReadString(bad_magic.data(), bad_magic.size(), decoded) == 0, "String frame rejects bad magic");

        auto bad_version = bytes;
        bad_version[4] = agv::Byte{9};
        Check(agv::detail::ReadString(bad_version.data(), bad_version.size(), decoded) == 0, "String frame rejects bad version");

        auto with_tail = bytes;
        with_tail.push_back(agv::Byte{0});
        decoded.clear();
        const auto used = agv::detail::ReadString(with_tail.data(), with_tail.size(), decoded);
        Check(used == bytes.size() && decoded == "agile-vision", "String frame consumes exactly one frame");

        auto truncated = bytes;
        truncated.resize(agv::detail::kPortableHeaderSize - 1);
        Check(agv::detail::ReadString(truncated.data(), truncated.size(), decoded) == 0, "String frame rejects truncated header");
    }

    void TestStringFrameCommitsAtEnd()
    {
        agv::ByteBuffer empty_frame;
        agv::detail::WriteString(empty_frame, "");
        std::string restored = "placeholder";
        const auto empty_used = agv::detail::ReadString(empty_frame.data(), empty_frame.size(), restored);
        Check(empty_used == empty_frame.size() && restored.empty(), "Empty string round-trips through one frame");

        agv::ByteBuffer malformed;
        agv::detail::WriteU32(malformed, agv::detail::kStringMagic);
        agv::detail::WriteU32(malformed, agv::detail::kPortableStreamVersion);
        agv::detail::WriteU32(malformed, 6);
        agv::detail::WriteU32(malformed, 1);
        malformed.push_back(agv::Byte{'x'});
        malformed.push_back(agv::Byte{'y'});
        std::string kept = "keep";
        const auto malformed_used = agv::detail::ReadString(malformed.data(), malformed.size(), kept);
        Check(malformed_used == 0, "String frame rejects a payload with trailing bytes");
        Check(kept == "keep", "Failed ReadString leaves the target string unchanged");
    }

    void TestStrUtilNumericConversions()
    {
        Check(agv::ToString(int32_t(-7)) == "-7", "ToString writes signed integers");
        Check(agv::ToString(uint64_t(18446744073709551615ull)) == "18446744073709551615", "ToString writes the full uint64 range");

        const double third = 1.0 / 3.0;
        const auto parsed_third = agv::ToDouble(agv::ToString(third));
        Check(parsed_third.has_value() && *parsed_third == third, "ToString/ToDouble round-trips a repeating fraction");

        const double tiny = 1e-7;
        const auto parsed_tiny = agv::ToDouble(agv::ToString(tiny));
        Check(parsed_tiny.has_value() && *parsed_tiny == tiny, "ToString/ToDouble round-trips small magnitudes");

        Check(!agv::ToInt32("abc").has_value(), "ToInt32 rejects non-numeric text");
        Check(!agv::ToInt32("12abc").has_value(), "ToInt32 rejects trailing garbage");
        Check(!agv::ToInt32(" 42 ").has_value(), "ToInt32 rejects surrounding blanks");
        Check(agv::ToInt32("-42").value_or(0) == -42, "ToInt32 parses negative values");
        Check(!agv::ToUInt32("-1").has_value(), "ToUInt32 rejects negative values instead of wrapping");
        Check(!agv::ToInt32("").has_value(), "ToInt32 rejects empty text");
    }

    void TestStrUtilEncodingConversions()
    {
        const std::string utf8_cn = "\xE4\xB8\xAD\xE6\x96\x87";
        const std::wstring wide_cn = agv::ToWide(utf8_cn);
        Check(wide_cn.size() == 2 && agv::ToUtf8(wide_cn) == utf8_cn, "UTF-8 and wide text round-trip for BMP characters");

        const std::string utf8_emoji = "\xF0\x9F\x99\x82";
        const std::wstring wide_emoji = agv::ToWide(utf8_emoji);
        const size_t expected_width = sizeof(wchar_t) == 4 ? 1 : 2;
        const bool width_ok = wide_emoji.size() == expected_width;
        Check(width_ok && agv::ToUtf8(wide_emoji) == utf8_emoji, "UTF-8 and wide text round-trip for non-BMP characters");

        Check(agv::ToWide("\xC3\x28").empty(), "ToWide rejects a broken continuation byte");
        Check(agv::ToWide("\xED\xA0\x80").empty(), "ToWide rejects a surrogate code point");

        std::string mixed = "\xE4\xB8\xAD" "AbC";
        agv::ToUpperAscii(mixed);
        Check(mixed == "\xE4\xB8\xAD" "ABC", "ToUpperAscii converts ASCII and keeps UTF-8 bytes");
        agv::ToLowerAscii(mixed);
        Check(mixed == "\xE4\xB8\xAD" "abc", "ToLowerAscii converts ASCII and keeps UTF-8 bytes");

        const std::string acp_text = agv::Utf8ToAcp(utf8_cn);
    #ifdef PLATFORM_WIN
        Check(!acp_text.empty() && agv::AcpToUtf8(acp_text) == utf8_cn, "ACP conversion round-trips without a trailing NUL");
        Check(agv::AcpToUtf8(acp_text).size() == utf8_cn.size(), "ACP conversion keeps the exact byte count");
    #else
        Check(acp_text.empty(), "ACP conversion is Windows-only");
    #endif
    }

    void TestNewUidFormat()
    {
        const std::string uid = agv::NewUid();
        const bool size_ok = uid.size() == 36;
        const bool dashes_ok = size_ok && uid[8] == '-' && uid[13] == '-' && uid[18] == '-' && uid[23] == '-';
        const bool lower_ok = size_ok && uid.find_first_not_of("0123456789abcdef-") == std::string::npos;
        const bool version_ok = size_ok && uid[14] == '4';
        const bool variant_ok = size_ok && (uid[19] == '8' || uid[19] == '9' || uid[19] == 'a' || uid[19] == 'b');
        Check(size_ok && dashes_ok && lower_ok && version_ok && variant_ok, "NewUid emits lowercase RFC 4122 v4 text");
        Check(agv::NewUid() != uid, "NewUid generates distinct identifiers");
    }

    void TestVecProxyRejectsOversizedCountInFrame()
    {
        agv::ByteBuffer frame;
        agv::detail::WriteU32(frame, agv::detail::kVecProxyMagic);
        agv::detail::WriteU32(frame, agv::detail::kPortableStreamVersion);
        agv::detail::WriteU32(frame, 4);
        agv::detail::WriteU32(frame, 0xFFFFFFFFu);
        agv::VecProxy<int> proxy;
        Check(proxy.loadBytes(frame.data(), frame.size()) == 0, "VecProxy rejects oversized count inside valid frame");
    }

    void TestDictProxyNestedFrameRoundTrip()
    {
        agv::DictProxy<int, std::string> src;
        src.mutableData()[1] = "one";
        src.mutableData()[2] = "two";
        auto bytes = src.serializeToBytes();
        agv::DictProxy<int, std::string> dst;
        const auto used = dst.loadBytes(bytes.data(), bytes.size());
        const auto& data = dst.data();
        Check(used == bytes.size() && data.size() == 2 && data.at(1) == "one" && data.at(2) == "two", "DictProxy frame survives a nested string payload");
    }

    void TestDataBufferPortablePayload()
    {
        // DataBuffer 载荷布局：[DataSpec 帧][基础段长度][基础段][字节表帧][value_size]。
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kInt, 1));
        buf.setIntValue(0x01020304, 0);
        auto bytes = buf.serializeToBytes();
        const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
        const bool little_ok = p[36] == 0x04 && p[37] == 0x03 && p[38] == 0x02 && p[39] == 0x01;
        agv::core::DataBuffer restored(agv::core::DataSpec::StaticArray(agv::core::DataType::kInt, 1));
        const auto used = restored.loadBytes(bytes.data(), bytes.size());
        const int value = restored.getIntValue(0).value_or(0);
        Check(little_ok && used == bytes.size() && value == 0x01020304, "DataBuffer encodes integer payload little-endian");
    }

    void TestDataBufferImageMetadataOnly()
    {
        agv::ImageData img{};
        img.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB32F);
        img.width = 640;
        img.height = 480;
        img.plane_count = 1;
        img.planes[0] = agv::ImagePlane{nullptr, 640u * 3u * 4u, 640u * 480u * 3u * 4u};

        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        buf.setImageValue(img, 0);
        auto bytes = buf.serializeToBytes();
        agv::core::DataBuffer restored(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        const auto used = restored.loadBytes(bytes.data(), bytes.size());
        const auto loaded = restored.getImageHandle(0);
        const bool meta_ok = loaded.has_value() && loaded->image().pixel_format == img.pixel_format;
        const bool dims_ok = loaded.has_value() && loaded->image().width == 640 && loaded->image().height == 480;
        const bool size_ok = loaded.has_value() && loaded->image().planes[0].size == img.planes[0].size
            && loaded->image().planes[0].stride == img.planes[0].stride;
        Check(
            used == bytes.size() && meta_ok && dims_ok && size_ok && loaded->image().planes[0].data == nullptr,
            "ImageData frame keeps metadata and drops process-local pointer"
        );
    }

    void TestImageDataFormatFields()
    {
        agv::ImageData img{};
        img.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB888);
        img.width = 4;
        img.height = 3;
        img.plane_count = 1;
        img.planes[0] = agv::ImagePlane{nullptr, 16, 48};
        Check(img.isValid(), "ImageData::isValid accepts consistent image");
        Check(img.channels() == 3 && img.bitDepth() == 8, "ImageData derives channels/bit depth from pixel format");
        Check(img.rowBytes() == 16, "ImageData::rowBytes honors plane stride");
        Check(img.elementBytes() == 1, "ImageData::elementBytes derives from bit depth");

        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        buf.setImageValue(img, 0);
        const auto got = buf.getImageHandle(0);
        Check(got.has_value() && got->image().pixel_format == static_cast<uint16_t>(agv::PixelFormat::kRGB888)
                  && got->image().width == 4 && got->image().height == 3
                  && got->image().planes[0].stride == 16 && got->image().planes[0].size == 48,
            "ImageData descriptor survives DataBuffer in-memory round-trip");
    }

    void TestImageDataOwnership()
    {
        agv::ImageData img{};
        img.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB888);
        img.width = 2;
        img.height = 2;
        img.plane_count = 1;
        auto owner = std::make_shared<int>(0);
        img.planes[0] = agv::ImagePlane{owner.get(), 6, 12};
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        buf.setImageValue(img, owner);
        Check(owner.use_count() == 2, "DataBuffer keeps image owner alive");

        const auto snapshot = buf.snapshot();
        Check(owner.use_count() == 3, "DataBufferSnapshot keeps image owner alive");

        agv::ImageData plain{};
        buf.setImageValue(plain);
        Check(owner.use_count() == 2, "Overwriting image releases owner from buffer");
    }

    void TestImageDataMultiplane()
    {
        agv::ImageData img{};
        img.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kYUV420P);
        img.width = 8;
        img.height = 8;
        img.plane_count = 3;
        img.planes[0] = agv::ImagePlane{nullptr, 8, 64};
        img.planes[1] = agv::ImagePlane{nullptr, 4, 16};
        img.planes[2] = agv::ImagePlane{nullptr, 4, 16};
        Check(img.isValid() && img.isPlanar(), "ImageData accepts planar YUV420P");
        Check(img.planeCount() == 3 && img.plane(1).stride == 4, "ImageData exposes per-plane stride");
    }

    void TestImagePixelsPersistence()
    {
        agv::ImageData img{};
        img.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB888);
        img.width = 2;
        img.height = 2;
        img.plane_count = 1;
        auto pixels = std::make_shared<agv::ByteBuffer>(12, agv::Byte{0x5A});
        img.planes[0] = agv::ImagePlane{pixels->data(), 6, 12};

        agv::core::DataBuffer src(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        src.setImageValue(img, pixels);
        const auto block = src.serializeImagePixels();
        Check(!block.empty(), "serializeImagePixels embeds pixels");
        Check(src.serializeImagePixels(agv::core::ImagePayloadPolicy::kMetadataOnly).empty(),
            "serializeImagePixels honors kMetadataOnly");

        agv::core::DataBuffer dst(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        const auto used = dst.loadImagePixels(block.data(), block.size());
        const auto restored = dst.getImageHandle(0);
        Check(used == block.size() && restored.has_value()
                  && restored->image().width == 2 && restored->image().height == 2
                  && restored->image().pixel_format == static_cast<uint16_t>(agv::PixelFormat::kRGB888)
                  && restored->image().planes[0].data != nullptr,
            "loadImagePixels restores descriptor and pixels");
        const agv::Byte* first = nullptr;
        if(restored.has_value() && restored->image().planes[0].data != nullptr){
            first = static_cast<const agv::Byte*>(restored->image().planes[0].data);
        }
        Check(first != nullptr && first[0] == agv::Byte{0x5A}, "restored pixels preserve payload bytes");
    }

    void TestDataBufferBoolRoundTrip()
    {
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kBool, 2));
        buf.setBoolValue(true, 0);
        buf.setBoolValue(false, 1);
        auto bytes = buf.serializeToBytes();
        agv::core::DataBuffer restored(agv::core::DataSpec::StaticArray(agv::core::DataType::kBool, 2));
        const auto used = restored.loadBytes(bytes.data(), bytes.size());
        const bool first = restored.getBoolValue(0).value_or(false);
        const bool second = restored.getBoolValue(1).value_or(true);
        Check(used == bytes.size() && first && !second, "DataBuffer bool payload round-trips");
    }

    void TestGlobalVariablePortableFrame()
    {
        agv::core::GlobalVariable var(agv::core::GlobalVariable::DT_INT);
        var.setInt(0x01020304);
        auto bytes = var.serializeToBytes();
        const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
        const bool magic_ok = p[0] == 0x47 && p[1] == 0x4C && p[2] == 0x42 && p[3] == 0x56;
        const bool little_ok = p[16] == 0x04 && p[17] == 0x03 && p[18] == 0x02 && p[19] == 0x01;
        agv::core::GlobalVariable dst(agv::core::GlobalVariable::DT_STRING);
        const auto used = dst.loadBytes(bytes.data(), bytes.size());
        Check(magic_ok && little_ok && used == bytes.size() && dst.getIntValue() == 0x01020304, "GlobalVariable frame uses little-endian payload");
    }

    void TestAbiVersionNegotiation()
    {
        Check(!agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiV1), "Tool ABI rejects obsolete v1 metadata layout");
        Check(!agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiV4), "Tool ABI rejects obsolete v4 metadata layout");
        Check(agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiCurrent), "Tool ABI accepts current version");
        Check(!agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiCurrent + 1), "Tool ABI rejects future version");
        Check(!agv::core::IsToolAbiVersionSupported(0), "Tool ABI rejects version zero");
    }

    void TestToolMetadataCopy()
    {
        agv::core::PinMetaC c_pins[2] = {};
        c_pins[0].key = "in";
        c_pins[0].pin_type = static_cast<int32_t>(agv::core::PinDirection::kIn);
        c_pins[0].data_type = static_cast<int32_t>(agv::core::DataType::kFloat);
        c_pins[0].array_size = 3;
        c_pins[0].alias = "source";
        c_pins[0].optional = 1;
        c_pins[1].key = "out";
        c_pins[1].pin_type = static_cast<int32_t>(agv::core::PinDirection::kOut);
        c_pins[1].data_type = static_cast<int32_t>(agv::core::DataType::kInt);

        agv::core::ToolMetaC c_meta;
        c_meta.abi_version = agv::core::kToolAbiCurrent;
        c_meta.clsid = "meta-tool";
        c_meta.name = "meta tool";
        c_meta.pin_count = 2;
        c_meta.pins = c_pins;
        agv::core::ToolMetadata meta;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta), "C ABI metadata copies to C++ value");
        Check(meta.clsid == "meta-tool" && meta.name == "meta tool", "Metadata preserves identity");
        Check(meta.pins.size() == 2, "Metadata preserves pin count");
        const auto& first = meta.pins[0];
        Check(first.key == "in" && first.direction == agv::core::PinDirection::kIn, "Pin key and direction survive copy");
        Check(first.data_type == agv::core::DataType::kFloat && first.array_size == 3, "Pin spec survives copy");
        Check(first.alias == "source" && first.optional, "Pin flags survive copy");
        // 立即拷贝语义：插件可复用 C 缓冲，已拷贝的 C++ 对象不受影响。
        c_pins[0].key = "mutated";
        Check(meta.pins[0].key == "in", "Copied metadata is detached from C buffer");
        // 元数据只描述输入/输出：旧版 kProp=2 之类的值必须被拒绝。
        c_pins[0].pin_type = 2;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects non-direction pin type");
        c_pins[0].pin_type = static_cast<int32_t>(agv::core::PinDirection::kIn);
        // 非法/未赋值的数据类型必须被拒绝（0 为 kUnk）。
        c_pins[0].data_type = 0;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects invalid data type");
        c_pins[0].data_type = static_cast<int32_t>(agv::core::DataType::kFloat);

        // v3：属性清单同样立即拷贝，并带独立上限与空指针校验。
        agv::core::PropertyMetaC c_props[1] = {};
        c_props[0].key = "gain";
        c_props[0].data_type = static_cast<int32_t>(agv::core::DataType::kFloat);
        c_props[0].array_size = 2;
        c_props[0].alias = "gain alias";
        c_props[0].editor_hint = static_cast<int32_t>(agv::core::PropertyEditorHint::kFolderPicker);
        c_meta.property_count = 1;
        c_meta.properties = c_props;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta), "C ABI property metadata copies");
        Check(meta.properties.size() == 1 && meta.properties[0].key == "gain", "Property key survives copy");
        Check(meta.properties[0].data_type == agv::core::DataType::kFloat && meta.properties[0].array_size == 2, "Property spec survives copy");
        Check(meta.properties[0].alias == "gain alias", "Property alias survives copy");
        Check(meta.properties[0].editor_hint == agv::core::PropertyEditorHint::kFolderPicker, "Property editor hint survives copy");
        c_props[0].editor_hint = 99;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects unknown property editor hint");
        c_props[0].editor_hint = static_cast<int32_t>(agv::core::PropertyEditorHint::kFolderPicker);
        // v5 起 PinMetaC 移除 deprecated；旧版结构体布局不再兼容。
        c_meta.abi_version = agv::core::kToolAbiV4;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "metadata rejects obsolete v4 layout");
        c_meta.abi_version = agv::core::kToolAbiCurrent;
        c_meta.property_count = agv::core::kToolMetaMaxProperties + 1;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects oversized property count");
        c_meta.property_count = 1;
        c_meta.properties = nullptr;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects null property array");
        c_meta.properties = c_props;

        // v4：默认值走并列数组，不改变 properties 的数组步长。
        const char* const c_defaults[] = {"7"};
        c_meta.property_defaults = c_defaults;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta), "v4 metadata copies property defaults");
        Check(!meta.properties.empty() && meta.properties[0].default_text == "7", "Property default text survives ABI copy");
        c_meta.property_defaults = nullptr;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta) && meta.properties[0].default_text.empty(), "Missing defaults leave default text empty");

        c_meta.pin_count = agv::core::kToolMetaMaxPins + 1;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects oversized pin count");
        c_meta.pin_count = 1;
        c_meta.pins = nullptr;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects null pin array");
        c_meta.pins = c_pins;
        c_meta.abi_version = agv::core::kToolAbiCurrent + 1;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects unsupported version");
        c_meta.abi_version = agv::core::kToolAbiCurrent;
        c_meta.clsid = nullptr;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects missing clsid");
    }

    void TestPropertyDefaultAndReset()
    {
        auto tool = std::make_unique<TestTool>("prop-default", true);
        auto* tool_p = tool.get();
        Check(tool_p->declareTestProperty("count", agv::core::DataSpec::SingleInt(), 7), "Property declared with default value");
        Check(tool_p->propertyInt("count").value_or(-1) == 7, "Default value is applied at declaration");
        Check(tool_p->setPropertyInt("count", 9) && tool_p->propertyInt("count").value_or(-1) == 9, "Property accepts new value");
        Check(tool_p->resetProperty("count") && tool_p->propertyInt("count").value_or(-1) == 7, "resetProperty restores default");
        const auto metas = tool_p->propertyMetadata();
        Check(metas.size() == 1 && metas[0].default_text == "7", "Property metadata exposes default text");
        Check(tool_p->declareTestProperty("plain", agv::core::DataSpec::SingleFloat()), "Property declared without default");
        Check(!tool_p->resetProperty("plain"), "resetProperty refuses property without default");
        Check(!tool_p->resetProperty("missing"), "resetProperty refuses unknown property");
    }

    void TestPropertyValidationAndNotification()
    {
        auto tool = std::make_unique<TestTool>("prop-validate", true);
        auto* tool_p = tool.get();
        tool_p->declareTestProperty("gain", agv::core::DataSpec::SingleInt(), 1);
        int changes = 0;
        tool_p->setTestPropertyValidator(
            [](const agv::core::PinKey& key, const agv::core::PropertyValue& value){
                if(key != "gain" || value.type != agv::core::DataType::kInt){
                    return true;
                }
                return value.int_value <= 100;
            }
        );
        tool_p->setTestPropertyChangedHandler(
            [&changes](const agv::core::PinKey&){
                ++changes;
            }
        );
        Check(!tool_p->setPropertyInt("gain", 200), "Validator rejects out-of-range value");
        Check(tool_p->propertyInt("gain").value_or(-1) == 1, "Rejected write leaves value unchanged");
        Check(changes == 0, "Rejected write fires no change notification");
        Check(tool_p->setPropertyInt("gain", 50), "Validator accepts in-range value");
        Check(tool_p->propertyInt("gain").value_or(-1) == 50 && changes == 1, "Accepted write updates value and notifies once");
    }

    void TestPropertyOpaqueState()
    {
        auto tool = std::make_unique<TestTool>("prop-bytes", true);
        auto* tool_p = tool.get();
        Check(tool_p->declareTestProperty("blob", agv::core::DataSpec::SingleBytes()), "Opaque bytes property declared");
        agv::ByteBuffer blob{std::byte{0x04}, std::byte{0x03}, std::byte{0x02}, std::byte{0x01}};
        Check(tool_p->setPropertyBytes("blob", blob), "Opaque bytes payload accepted");
        const auto loaded = tool_p->propertyBytes("blob");
        Check(loaded.has_value() && *loaded == blob, "Opaque bytes read back unchanged");
        Check(!tool_p->propertyBytes("missing").has_value(), "Unknown property yields no bytes");
        Check(!tool_p->setPropertyBytes("blob", blob, 5), "Out-of-range bytes index rejected");

        const auto frame = tool_p->serializeToBytes();
        auto restored = std::make_unique<TestTool>("prop-bytes-2", true);
        auto* restored_p = restored.get();
        Check(restored_p->loadBytes(frame.data(), frame.size()) == frame.size(), "Tool frame with bytes property loads");
        const auto restored_blob = restored_p->propertyBytes("blob");
        Check(restored_blob.has_value() && *restored_blob == blob, "Opaque bytes property survives round-trip");
    }











    void TestToolFactoryConcurrentCreate()
    {
        agv::core::ToolFactory factory;
        Check(
            factory.registerCreator("test-tool", [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }),
            "Concurrent factory creator registered"
        );
        constexpr int kThreadCount = 4;
        constexpr int kPerThread = 50;
        std::atomic<int> created{0};
        std::vector<std::thread> workers;
        workers.reserve(kThreadCount);
        for(int t = 0; t < kThreadCount; ++t){
            workers.emplace_back([&factory, &created, t](){
                for(int i = 0; i < kPerThread; ++i){
                    auto tool = factory.createTool("test-tool", "cf-" + std::to_string(t) + "-" + std::to_string(i));
                    if(tool != nullptr){
                        created.fetch_add(1);
                    }
                }
            });
        }
        for(auto& worker : workers){
            worker.join();
        }
        Check(created.load() == kThreadCount * kPerThread, "Concurrent createTool calls are serialized");
    }



    // 在 requestOutputData 内阻塞的探针：用于稳定构造“执行正在进行”的窗口。
    class BlockingProbeTool : public agv::core::Tool
    {
    public:
        explicit BlockingProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
            declareSinkPins({{"in", agv::core::DataSpec::SingleInt(), "in", true}});
            declareProperty("GateValue", agv::core::DataSpec::SingleInt(), "Gate value", 1);
        }
        std::string getClsGuid()const override{ return "blocking-probe-tool"; }
        std::atomic_bool started{false};
        std::atomic_bool release{false};

    protected:
        bool requestOutputData(agv::core::ExecutionScope&) override
        {
            started.store(true);
            while(!release.load()){
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return true;
        }
    };


    void TestCrossEngineReservationWindow()
    {
        agv::core::Engine engine_a(1);
        agv::core::Engine engine_b(1);
        auto blocker_a = std::make_shared<agv::core::Process>("reservation-blocker-a");
        auto blocker_tool_a = std::make_unique<BlockingProbeTool>("reservation-blocker-tool-a");
        auto* blocker_tool_a_p = blocker_tool_a.get();
        Check(blocker_a->appendTool(std::move(blocker_tool_a)), "Reservation blocker A tool appended");
        auto blocker_b = std::make_shared<agv::core::Process>("reservation-blocker-b");
        auto blocker_tool_b = std::make_unique<BlockingProbeTool>("reservation-blocker-tool-b");
        auto* blocker_tool_b_p = blocker_tool_b.get();
        Check(blocker_b->appendTool(std::move(blocker_tool_b)), "Reservation blocker B tool appended");
        const auto blocker_a_id = engine_a.commit(blocker_a.get(), agv::core::Engine::ResultCallback());
        const auto blocker_b_id = engine_b.commit(blocker_b.get(), agv::core::Engine::ResultCallback());
        Check(blocker_a_id != agv::core::kNullId && blocker_b_id != agv::core::kNullId, "Both blocker works committed");
        Check(WaitUntil(blocker_tool_a_p->started, std::chrono::seconds(2))
                  && WaitUntil(blocker_tool_b_p->started, std::chrono::seconds(2)),
            "Both engines are occupied before target submission");
        auto target = std::make_shared<agv::core::Process>("reservation-target");
        Check(target->appendTool(std::make_unique<TestTool>("reservation-target-tool", true)), "Reservation target tool appended");
        const auto reserved_id = engine_a.commit(target.get(), agv::core::Engine::ResultCallback());
        Check(reserved_id != agv::core::kNullId, "First engine reserves the queued target");
        const auto rejected_id = engine_b.commit(target.get(), agv::core::Engine::ResultCallback());
        Check(rejected_id == agv::core::kNullId, "Second engine rejects the target before execution starts");
        blocker_tool_a_p->release.store(true);
        blocker_tool_b_p->release.store(true);
        Check(engine_a.wait(blocker_a_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Reservation blocker A completes");
        Check(engine_b.wait(blocker_b_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Reservation blocker B completes");
        Check(engine_a.wait(reserved_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Reserved target completes after blocker");
        const auto retry_id = engine_b.commit(target.get(), agv::core::Engine::ResultCallback());
        Check(retry_id != agv::core::kNullId, "Second engine can commit after the reservation completes");
        Check(engine_b.wait(retry_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Second engine completes the retried target");
    }

    void TestEngineDestructionReleasesQueuedReservation()
    {
        auto target = std::make_shared<agv::core::Process>("destroy-target");
        Check(target->appendTool(std::make_unique<TestTool>("destroy-target-tool", true)), "Destructor target tool appended");
        auto blocker = std::make_shared<agv::core::Process>("destroy-blocker");
        auto blocker_tool = std::make_unique<BlockingProbeTool>("destroy-blocker-tool");
        auto* blocker_tool_p = blocker_tool.get();
        Check(blocker->appendTool(std::move(blocker_tool)), "Destructor blocker tool appended");
        agv::core::WorkHandle queued_handle;
        auto callback_target = std::make_shared<agv::core::Process>("destroy-callback-target");
        Check(callback_target->appendTool(std::make_unique<TestTool>("destroy-callback-target-tool", true)),
            "Destructor callback target tool appended");
        std::atomic<int> callback_count{0};
        std::atomic_bool callback_cancelled{false};
        std::thread releaser;
        {
            agv::core::Engine engine(1);
            const auto blocker_id = engine.commit(blocker.get(), agv::core::Engine::ResultCallback());
            Check(blocker_id != agv::core::kNullId, "Destructor blocker committed");
            Check(WaitUntil(blocker_tool_p->started, std::chrono::seconds(2)), "Destructor blocker is executing");
            queued_handle = engine.commitWithResult(target.get());
            Check(queued_handle.isValid(), "Queued target work handle is valid before destruction");
            const auto callback_id = engine.commit(callback_target.get(), agv::core::Engine::ResultCallback(
                [&callback_count, &callback_cancelled](const agv::core::WorkResult& result){
                    callback_count.fetch_add(1);
                    callback_cancelled.store(result.cancelled);
                }));
            Check(callback_id != agv::core::kNullId, "Queued callback target is submitted before destruction");
            releaser = std::thread([blocker_tool_p]{
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                blocker_tool_p->release.store(true);
            });
        }
        if(releaser.joinable()){
            releaser.join();
        }
        Check(queued_handle.result.wait_for(std::chrono::seconds(2)) == std::future_status::ready,
            "Engine destruction fulfills a queued work handle");
        const auto queued_result = queued_handle.result.get();
        Check(!queued_result.success && queued_result.cancelled, "Dropped queued work is reported cancelled");
        Check(callback_count.load() == 1 && callback_cancelled.load(),
            "Dropped queued work invokes its result callback with cancelled result");
        agv::core::Engine next(1);
        const auto retry_id = next.commit(target.get(), agv::core::Engine::ResultCallback());
        Check(retry_id != agv::core::kNullId, "Process reservation is released after engine destruction");
        Check(next.wait(retry_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Target completes in the next engine");
    }


    void TestEngineIdentityDoesNotAliasAfterDestruction()
    {
        auto process = std::make_shared<agv::core::Process>("engine-id-target");
        Check(process->appendTool(std::make_unique<TestTool>("engine-id-tool", true)), "Engine identity target tool appended");
        uint64_t first_id = 0;
        {
            agv::core::Engine first(1);
            first_id = first.id();
            Check(first_id != 0, "Engine exposes a nonzero unique id");
            const auto handle = first.commitWithResult(process.get());
            Check(handle.isValid(), "Engine identity target commits");
            Check(first.wait(handle.work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Engine identity target completes");
        }
        agv::core::Engine second(1);
        Check(second.id() != first_id, "New engine has a different identity");
        agv::core::ExecutionScope scope = MakeTestScope();
        scope.engine = &second;
        Check(agv::core::process_run_control::Wait(process.get(), scope, std::chrono::milliseconds(50))
                  == agv::core::Engine::WaitResult::kNotFound,
            "New engine does not inherit the destroyed engine's last work");
        const auto retry = second.commitWithResult(process.get());
        Check(retry.isValid() && second.wait(retry.work_id, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk,
            "New engine runs the process independently");
    }

    // 在自身工作线程里请求停止所在循环：验证 Engine 不会因 join 循环线程而自锁。
    class StopLoopProbeTool : public agv::core::Tool
    {
    public:
        explicit StopLoopProbeTool(const std::string& iid)
            : agv::core::Tool(iid)
        {
        }
        std::string getClsGuid()const override{ return "stop-loop-probe-tool"; }
        std::atomic_bool stop_called{false};

    protected:
        bool requestOutputData(agv::core::ExecutionScope& scope) override
        {
            auto* process = hostProcess();
            if(scope.engine != nullptr && process != nullptr){
                scope.engine->stopLoop(process->getRoot());
                stop_called.store(true);
            }
            return true;
        }
    };

    void TestConfigWriteGateUnderExecution()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("gate-process");
        auto tool = std::make_unique<BlockingProbeTool>("gate-tool");
        auto* tool_p = tool.get();
        Check(process->appendTool(std::move(tool)), "Gate tool appended");
        auto source = std::make_unique<TestTool>("gate-source", true);
        auto* source_p = source.get();
        source_p->addTestSourcePin("extra", std::make_shared<agv::core::SourcePin>(agv::core::DataSpec::SingleInt()));
        auto* source_pin = source_p->sourcePin("extra");
        auto scope = MakeTestScope();
        scope.engine = &engine;
        const auto wid = engine.commit(process.get(), agv::core::Engine::ResultCallback(), &scope);
        Check(wid != agv::core::kNullId, "Gate work commits");
        Check(WaitUntil(tool_p->started, std::chrono::seconds(2)), "Blocking tool starts");
        Check(!tool_p->setPropertyInt("GateValue", 9), "Property write rejected while executing");
        tool_p->setName("blocked-name");
        Check(tool_p->nameCopy() == "unnamed", "Name change rejected while executing");
        Check(!tool_p->connect("in", source_pin), "Pin connection rejected while executing");
        tool_p->release.store(true);
        Check(engine.wait(wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk, "Gate work completes");
        Check(!process->isExecuting(), "Process execution flag clears after work");
        Check(tool_p->setPropertyInt("GateValue", 9), "Property write accepted after execution");
    }

    void TestLoopStopFromWorkerThread()
    {
        agv::core::Engine engine(2);
        auto process = std::make_shared<agv::core::Process>("loop-worker-stop");
        auto tool = std::make_unique<StopLoopProbeTool>("loop-worker-stop-tool");
        auto* tool_p = tool.get();
        Check(process->appendTool(std::move(tool)), "Loop worker-stop tool appended");
        agv::core::LoopOptions options;
        Check(engine.startLoop(process.get(), options), "Loop starts for worker-stop test");
        Check(engine.waitLoop(process.get(), std::chrono::seconds(5)), "Loop stops when a tool requests stopLoop");
        Check(tool_p->stop_called.load(), "Tool invoked stopLoop from its worker thread");
        engine.stopLoop(process.get());
    }

    void TestChildOutlivesParent()
    {
        auto parent = std::make_shared<agv::core::Process>("parent-lifetime");
        auto child = std::make_shared<agv::core::Process>("child-lifetime");
        Check(parent->appendChild(child), "Child attached for lifetime test");
        parent.reset();
        Check(child->parent() == nullptr, "Parent destruction clears child parent pointer");
        Check(child->getRoot() == child.get(), "Detached child becomes its own root");
    }

    void TestExecutingDescendantBlocksTreeEdits()
    {
        agv::core::Engine engine(2);
        auto parent = std::make_shared<agv::core::Process>("tree-edit-parent");
        auto child = std::make_shared<agv::core::Process>("tree-edit-child");
        auto grandchild = std::make_shared<agv::core::Process>("tree-edit-grandchild");
        auto tool = std::make_unique<BlockingProbeTool>("tree-edit-tool");
        auto* tool_p = tool.get();
        Check(grandchild->appendTool(std::move(tool)), "Grandchild tool appended");
        Check(child->appendChild(grandchild), "Grandchild attached");
        Check(parent->appendChild(child), "Child attached");
        auto scope = MakeTestScope();
        scope.engine = &engine;
        const auto wid = engine.commit(grandchild.get(), agv::core::Engine::ResultCallback(), &scope);
        Check(wid != agv::core::kNullId, "Grandchild work commits");
        Check(WaitUntil(tool_p->started, std::chrono::seconds(2)), "Grandchild tool starts");
        Check(!parent->removeChild("tree-edit-child"), "Removing subtree with executing descendant rejected");
        Check(!parent->clearChildren(), "Clearing children with executing descendant rejected");
        Check(parent->sizeOfChildren() == 1, "Executing subtree remains attached");
        auto running = std::make_shared<agv::core::Process>("tree-edit-running");
        auto running_tool = std::make_unique<BlockingProbeTool>("tree-edit-running-tool");
        auto* running_tool_p = running_tool.get();
        Check(running->appendTool(std::move(running_tool)), "Running child tool appended");
        auto running_scope = MakeTestScope();
        running_scope.engine = &engine;
        const auto running_wid = engine.commit(running.get(), agv::core::Engine::ResultCallback(), &running_scope);
        Check(running_wid != agv::core::kNullId, "Running child work commits");
        Check(WaitUntil(running_tool_p->started, std::chrono::seconds(2)), "Running child tool starts");
        Check(!parent->appendChild(running), "Appending an executing process rejected");
        running_tool_p->release.store(true);
        tool_p->release.store(true);
        Check(engine.wait(running_wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk, "Running child work completes");
        Check(engine.wait(wid, std::chrono::seconds(3)) == agv::core::Engine::WaitResult::kOk, "Grandchild work completes");
    }

    agv::ByteBuffer MakeMalformedToolFrame(const std::string& iid)
    {
        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "test-tool");
        agv::core::detail::WriteString(payload, iid);
        agv::core::detail::WriteString(payload, iid);
        agv::core::detail::WriteU32(payload, 0);
        agv::core::detail::WriteU32(payload, 0xFFFFFFFFu);
        agv::ByteBuffer frame;
        agv::core::detail::WriteFrameHeader(frame, agv::core::detail::kToolFrameMagic, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());
        return frame;
    }

    void TestTopologyRejectsHugeCounts()
    {
        agv::core::Process root("huge-count-root");
        auto tool = std::make_unique<TestTool>("keep-tool", true);
        auto* tool_p = tool.get();
        Check(root.appendTool(std::move(tool)), "Root tool appended before malformed load");
        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "bad-root");
        agv::core::detail::WriteString(payload, "bad");
        agv::core::detail::WriteU32(payload, 0xFFFFFFFFu);
        agv::ByteBuffer frame;
        agv::core::detail::WriteFrameHeader(frame, agv::core::detail::kProcessFrameMagic, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());
        bool threw = false;
        size_t used = 1;
        try{
            used = root.loadBytes(frame.data(), frame.size(), nullptr);
        }catch(...){
            threw = true;
        }
        Check(!threw && used == 0, "Huge tool count is rejected without throwing");
        auto snapshot = root.toolSnapshot();
        Check(snapshot.size() == 1 && snapshot.front() == tool_p, "Malformed process frame keeps existing tools");
        auto bad_tool = std::make_unique<TestTool>("link-giant", true);
        auto* bad_tool_p = bad_tool.get();
        const auto bad_frame = MakeMalformedToolFrame("link-giant");
        threw = false;
        used = 1;
        try{
            used = bad_tool_p->loadBytes(bad_frame.data(), bad_frame.size());
        }catch(...){
            threw = true;
        }
        Check(!threw && used == 0, "Huge link count is rejected without throwing");
    }

    void TestTopologyLoadIsTransactional()
    {
        agv::ByteBuffer first_frame;
        {
            auto t = std::make_unique<TestTool>("fault-tool", true);
            first_frame = t->serializeToBytes();
        }
        agv::ByteBuffer payload;
        agv::core::detail::WriteString(payload, "fault-root");
        agv::core::detail::WriteString(payload, "fault");
        agv::core::detail::WriteU32(payload, 2);
        agv::core::detail::WriteBytes(payload, first_frame.data(), first_frame.size());
        const auto bad_frame = MakeMalformedToolFrame("fault-second");
        agv::core::detail::WriteBytes(payload, bad_frame.data(), bad_frame.size());
        agv::ByteBuffer frame;
        agv::core::detail::WriteFrameHeader(frame, agv::core::detail::kProcessFrameMagic, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());
        agv::core::Process target("target");
        auto existing_a = std::make_unique<TestTool>("fault-tool", true);
        auto existing_b = std::make_unique<TestTool>("fault-second", true);
        auto* existing_a_p = existing_a.get();
        auto* existing_b_p = existing_b.get();
        Check(target.appendTool(std::move(existing_a)), "Existing tool a prepared for transactional load");
        Check(target.appendTool(std::move(existing_b)), "Existing tool b prepared for transactional load");
        Check(target.loadBytes(frame.data(), frame.size(), nullptr) == 0, "Failure mid-frame rejects load");
        auto snapshot = target.toolSnapshot();
        Check(snapshot.size() == 2 && snapshot[0] == existing_a_p && snapshot[1] == existing_b_p, "Failed load leaves existing tools intact");
        Check(target.aliasCopy() == "null", "Failed load leaves process alias intact");
    }

    void TestTopologyNoFactoryReusesTools()
    {
        auto source = std::make_shared<agv::core::Process>("source-reuse");
        source->appendTool(std::make_unique<TestTool>("reuse-a", true));
        source->appendTool(std::make_unique<TestTool>("reuse-b", true));
        const auto bytes = source->serializeToBytes();
        agv::core::Process target("target-reuse");
        auto target_b = std::make_unique<TestTool>("reuse-b", true);
        auto target_a = std::make_unique<TestTool>("reuse-a", true);
        auto extra = std::make_unique<TestTool>("reuse-extra", true);
        auto* target_a_p = target_a.get();
        auto* target_b_p = target_b.get();
        Check(target.appendTool(std::move(target_b)), "Target tool b appended");
        Check(target.appendTool(std::move(target_a)), "Target tool a appended");
        Check(target.appendTool(std::move(extra)), "Target extra tool appended");
        const size_t used = target.loadBytes(bytes.data(), bytes.size(), nullptr);
        Check(used == bytes.size(), "No-factory process load succeeds");
        auto snapshot = target.toolSnapshot();
        Check(snapshot.size() == 2 && snapshot[0] == target_a_p && snapshot[1] == target_b_p, "No-factory load reuses and reorders tools");
    }

    void TestCrossProcessConnectionRejected()
    {
        agv::core::Process sink_proc("sink-proc");
        agv::core::Process source_proc("source-proc");
        auto sink_tool = std::make_unique<TestTool>("sink-tool", true);
        auto source_tool = std::make_unique<TestTool>("source-tool", true);
        auto* sink_p = sink_tool.get();
        auto* source_p = source_tool.get();
        source_p->addTestSourcePin("extra", std::make_shared<agv::core::SourcePin>(agv::core::DataSpec::SingleInt()));
        Check(sink_proc.appendTool(std::move(sink_tool)), "Sink tool appended to its process");
        Check(source_proc.appendTool(std::move(source_tool)), "Source tool appended to its process");
        Check(!sink_p->connect("in", source_p->sourcePin("extra")), "Cross-process pin connection is rejected");
    }


    void TestEngineZeroThreadClamped()
    {
        agv::core::Engine engine(0);
        auto process = std::make_shared<agv::core::Process>("zero-thread-proc");
        process->appendTool(std::make_unique<TestTool>("zero-thread-tool", true));
        const auto wid = engine.commit(process.get(), agv::core::Engine::ResultCallback());
        Check(wid != agv::core::kNullId, "Engine(0) still accepts work");
        Check(engine.wait(wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Engine(0) clamps to one worker and completes");
        agv::core::WorkResult result;
        Check(engine.getResult(wid, &result) && result.success, "Engine(0) work succeeds");
    }

    void TestCompletedWaitSurvivesResultEviction()
    {
        agv::core::Engine engine(1, 1);
        auto child = std::make_shared<agv::core::Process>("wait-evict-child");
        child->appendTool(std::make_unique<TestTool>("wait-evict-child-tool", true));
        auto child_scope = MakeTestScope();
        child_scope.engine = &engine;
        const auto child_wid = engine.commit(child.get(), agv::core::Engine::ResultCallback(), &child_scope);
        Check(child_wid != agv::core::kNullId, "Evict target child commits");
        Check(engine.wait(child_wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Evict target child completes");
        auto other = std::make_shared<agv::core::Process>("wait-evict-other");
        other->appendTool(std::make_unique<TestTool>("wait-evict-other-tool", true));
        auto other_scope = MakeTestScope();
        other_scope.engine = &engine;
        const auto other_wid = engine.commit(other.get(), agv::core::Engine::ResultCallback(), &other_scope);
        Check(other_wid != agv::core::kNullId, "Evicting work commits");
        Check(engine.wait(other_wid, std::chrono::seconds(2)) == agv::core::Engine::WaitResult::kOk, "Evicting work completes");
        agv::core::WorkResult evicted;
        Check(!engine.getResult(child_wid, &evicted), "Child result is evicted from result table");
        Check(
            agv::core::process_run_control::Wait(child.get(), child_scope, std::chrono::milliseconds(100)) == agv::core::Engine::WaitResult::kOk,
            "Wait reports completed child even after result eviction"
        );
    }


    void TestEvictedWaitSemanticsAndWorkHandle()
    {
        agv::core::Engine engine(1, 1);
        auto first = std::make_shared<agv::core::Process>("evict-wait-first");
        first->appendTool(std::make_unique<TestTool>("evict-wait-first-tool", true));
        auto second = std::make_shared<agv::core::Process>("evict-wait-second");
        second->appendTool(std::make_unique<TestTool>("evict-wait-second-tool", true));
        const auto first_handle = engine.commitWithResult(first.get());
        Check(first_handle.isValid(), "Eviction semantics: first work commits with handle");
        Check(first_handle.result.wait_for(std::chrono::seconds(2)) == std::future_status::ready
                  && first_handle.result.get().success,
            "Eviction semantics: first work succeeds through its handle");
        const auto second_handle = engine.commitWithResult(second.get());
        Check(second_handle.isValid(), "Eviction semantics: second work commits with handle");
        Check(second_handle.result.wait_for(std::chrono::seconds(2)) == std::future_status::ready
                  && second_handle.result.get().success,
            "Eviction semantics: second work succeeds and evicts the first result");
        agv::core::WorkResult evicted_result;
        Check(!engine.getResult(first_handle.work_id, &evicted_result), "Eviction semantics: getResult no longer has the evicted result");
        Check(engine.wait(first_handle.work_id, std::chrono::milliseconds(0)) == agv::core::Engine::WaitResult::kNotFound,
            "Eviction semantics: generic wait reports an evicted result as kNotFound by design");
        Check(first_handle.result.get().success, "Eviction semantics: WorkHandle keeps the evicted result alive");
    }

    void TestToolFactoryCreatorClsidMismatch()
    {
        agv::core::ToolFactory factory;
        Check(factory.registerCreator("expected-clsid", [](const std::string& iid){
            return agv::core::MakeTool<TestTool>(iid, true);
        }), "Mismatched creator registered");
        Check(factory.createTool("expected-clsid", "mismatch-tool") == nullptr, "Creator returning a different clsid is rejected");
    }


    void TestImageHandleOwnership()
    {
        struct ImageOwner
        {
            std::vector<uint8_t> pixels;
            bool* destroyed = nullptr;
            ~ImageOwner()
            {
                if(destroyed != nullptr){
                    *destroyed = true;
                }
            }
        };
        bool destroyed = false;
        auto owner = std::make_shared<ImageOwner>();
        owner->pixels.assign(16, 0);
        owner->pixels[0] = 42;
        owner->pixels[15] = 99;
        owner->destroyed = &destroyed;
        agv::ImageData view{};
        view.width = 4;
        view.height = 4;
        view.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kGray8);
        view.plane_count = 1;
        view.planes[0] = agv::ImagePlane{owner->pixels.data(), 4, 16};
        agv::ImageHandle original(view, owner);
        std::optional<agv::ImageHandle> buffer_handle;
        std::optional<agv::ImageHandle> snapshot_handle;
        {
            agv::core::DataBuffer buffer(agv::core::DataSpec::SingleImage());
            buffer.setImageValue(original);
            buffer_handle = buffer.getImageHandle();
            Check(buffer_handle.has_value() && buffer_handle->hasOwner(), "DataBuffer exposes owning image handle");
            agv::core::DataBufferSnapshot snapshot = buffer.snapshot();
            snapshot_handle = snapshot.getImageHandle();
            Check(snapshot_handle.has_value() && snapshot_handle->hasOwner(), "Snapshot exposes owning image handle");
        }
        owner.reset();
        Check(!destroyed, "Buffer/snapshot handles keep the image owner alive");
        const auto* data = buffer_handle.has_value() ? static_cast<const uint8_t*>(buffer_handle->image().planes[0].data) : nullptr;
        Check(data != nullptr && data[0] == 42 && data[15] == 99, "Owning image handle preserves pixel bytes");
        agv::ImageHandle copy = *buffer_handle;
        buffer_handle.reset();
        snapshot_handle.reset();
        Check(!destroyed, "Copied ImageHandle keeps the image owner alive");
        original = agv::ImageHandle();
        copy = agv::ImageHandle();
        Check(destroyed, "Image owner is released after the last handle drops");
    }


    void TestRuntimeIidUniqueness()
    {
        agv::core::Process process("iid-proc");
        Check(process.appendTool(std::make_unique<TestTool>("same-tool", true)), "First tool iid accepted");
        Check(!process.appendTool(std::make_unique<TestTool>("same-tool", true)), "Duplicate tool iid rejected");
        Check(process.sizeOfTools() == 1, "Duplicate tool not appended");
        Check(!process.insertTool(process.end(), agv::core::MakeTool<TestTool>("same-tool", true)), "Duplicate tool iid insert rejected");
        auto child = std::make_shared<agv::core::Process>("same-child");
        Check(process.appendChild(child), "First child iid accepted");
        auto duplicate_child = std::make_shared<agv::core::Process>("same-child");
        Check(!process.appendChild(duplicate_child), "Duplicate child iid rejected");
        auto root_with_collision = std::make_shared<agv::core::Process>("root-with-collision");
        auto leaf = std::make_shared<agv::core::Process>("same-child");
        Check(root_with_collision->appendChild(leaf), "Subtree with colliding descendant prepared");
        Check(!process.appendChild(root_with_collision), "Tree merge with colliding descendant iid rejected");
        auto root_with_unique = std::make_shared<agv::core::Process>("root-with-unique");
        auto unique_leaf = std::make_shared<agv::core::Process>("unique-child");
        Check(root_with_unique->appendChild(unique_leaf), "Subtree with unique iid prepared");
        Check(process.appendChild(root_with_unique), "Tree merge with unique iids accepted");
    }


    void TestDataBufferCopyAccessors()
    {
        agv::core::DataBuffer strings(agv::core::DataSpec::StaticArray(agv::core::DataType::kString, 2));
        Check(!strings.getStringValueCopy(0).has_value(), "Unset string slot yields no copy");
        strings.setStringValue("alpha", 0);
        Check(strings.getStringValueCopy(0) == std::optional<std::string>("alpha"), "String copy accessor returns value");
        strings.setStringValue("beta", 0);
        const auto copied = strings.getStringValueCopy(0);
        strings.setStringValue("gamma", 0);
        Check(copied.has_value() && *copied == "beta", "String copy accessor is detached from later writes");
        Check(!strings.getStringValueCopy(5).has_value(), "String copy accessor rejects out-of-range index");
        agv::core::DataBuffer bytes(agv::core::DataSpec::StaticArray(agv::core::DataType::kBytes, 2));
        agv::ByteBuffer payload{std::byte{1}, std::byte{2}};
        bytes.setBytesValue(payload.data(), payload.size(), 0);
        auto all = bytes.getAllBytesValuesCopy();
        Check(all.size() == 2 && all[0] == payload, "Bytes copy accessor returns detached table");
        agv::ByteBuffer other{std::byte{3}};
        bytes.setBytesValue(other.data(), other.size(), 0);
        Check(all[0] == payload, "Bytes copy accessor ignores later writes");
    }

}

int main()
{
    TestProcessRunsAllToolsOnFailure();
    TestDataflowCycleDetection();
    TestTopologicalOrder();
    TestTopologicalSortRejectsCycle();
    TestProcessRunControlInline();
    TestStructureEditBlockedWhileExecuting();
    TestConcurrentStructureEdits();
    TestWorkHandleOutlivesResultTable();
    TestProcessTreeInvariants();
    TestRunningChildCannotBeRemoved();
    TestProcessRejectsConcurrentEngines();
    TestSyncRunProcessPropagatesFailure();
    TestWorkResultCallbackAndQuery();
    TestEngineAggregatesWork();
    TestDataBufferSnapshotIsolation();
    TestParallelLayersRespectDependencies();
    TestParallelLayersPropagateFailure();
    TestTopologySerializationRoundTrip();
    TestSyncRunInjectsEngine();
    TestParallelLayersUseEnginePool();
    TestCancelFromWorkingThreadDoesNotDeadlock();
    TestDefaultRunUsesTopologicalOrder();
    TestDefaultRunKeepsConfiguredOrderForIndependentTools();
    TestDefaultRunRejectsCycle();
    TestPlanInvalidatedByNewConnection();
    TestRunInConfiguredOrderKeepsLegacySemantics();
    TestScopeAbortStopsRun();
    TestScopeDeadlineStopsRun();
    TestEngineVisibleInTool();
    TestSyncChildInheritsScope();
    TestCancelPropagatesThroughScope();
    TestEngineRejectsCycleBeforeCommit();
    TestEngineLoopRunsMaxCycles();
    TestEngineLoopStopsOnRequest();
    TestAsyncChildCancelledWithParent();
    TestSealedPinLayoutRejectsNewPin();
    TestDataSpecCompatibility();
    TestConnectRejectsIncompatibleSpec();
    TestFrameWithUndeclaredPinRejected();
    TestSinkPinFallbackValue();
    TestDeclareSinkPinsWithDefault();
    TestTopologyCodecDirectUse();
    TestLegacyPropPinFrameMigration();
    TestTopologyFrameReadsV2Format();
    TestProjectTopologyRoundTrip();
    TestTopologyFrameRejectsMalformed();
    TestPortableFrameHeaderAndEndian();
    TestPortableScalarArrayRoundTrip();
    TestPortableFrameRejectsCorruption();
    TestStringFrameCommitsAtEnd();
    TestStrUtilNumericConversions();
    TestStrUtilEncodingConversions();
    TestNewUidFormat();
    TestVecProxyRejectsOversizedCountInFrame();
    TestDictProxyNestedFrameRoundTrip();
    TestDataBufferPortablePayload();
    TestDataBufferImageMetadataOnly();
    TestImageDataFormatFields();
    TestImageDataOwnership();
    TestImageDataMultiplane();
    TestImagePixelsPersistence();
    TestDataBufferBoolRoundTrip();
    TestGlobalVariablePortableFrame();
    TestChildProcessTreeRoundTrip();
    TestLegacyChildSegmentWithActiveIid();
    TestChildProcessTreeDepthLimit();
    TestAbiVersionNegotiation();
    TestToolMetadataCopy();
    TestPropertyDefaultAndReset();
    TestPropertyValidationAndNotification();
    TestPropertyOpaqueState();
    TestToolFactoryConcurrentCreate();
    TestConfigWriteGateUnderExecution();
    TestLoopStopFromWorkerThread();
    TestChildOutlivesParent();
    TestExecutingDescendantBlocksTreeEdits();
    TestTopologyRejectsHugeCounts();
    TestTopologyLoadIsTransactional();
    TestTopologyNoFactoryReusesTools();
    TestCrossProcessConnectionRejected();
    TestEngineZeroThreadClamped();
    TestCompletedWaitSurvivesResultEviction();
    TestToolFactoryCreatorClsidMismatch();
    TestImageHandleOwnership();
    TestRuntimeIidUniqueness();
    TestDataBufferCopyAccessors();
    TestCrossEngineReservationWindow();
    TestEngineDestructionReleasesQueuedReservation();
    TestEngineIdentityDoesNotAliasAfterDestruction();
    TestEngineLoopFailureBackoff();
    TestEvictedWaitSemanticsAndWorkHandle();
    if(gFailures != 0){
        std::printf("SMOKE TEST FAILED: %d case(s)\n", gFailures);
        return 1;
    }
    std::printf("SMOKE TEST PASSED\n");
    return 0;
}
