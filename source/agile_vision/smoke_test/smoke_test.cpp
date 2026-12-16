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

namespace {

    int stFailures = 0;

    void Check(bool ok, const char* case_name)
    {
        if(!ok){
            std::printf("[FAIL] %s\n", case_name);
            ++stFailures;
        }else{
            std::printf("[ OK ] %s\n", case_name);
        }
        // 崩溃/断言退出时 stdout 可能未刷新，逐条刷新以便定位最后一个通过的用例。
        std::fflush(stdout);
    }

    void TestLineRoundTrip()
    {
        agv::Line2 src(agv::Point2{1, 2}, agv::Point2{3, 4});
        auto bytes = src.serializeToBytes();
        agv::Line2 dst(agv::Point2{0, 0}, agv::Point2{0, 0});
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool p1_ok = dst.p1().x == 1 && dst.p1().y == 2;
        const bool p2_ok = dst.p2().x == 3 && dst.p2().y == 4;
        Check(size_ok && p1_ok && p2_ok, "Line2 serialize/load round-trip");
    }

    void TestPointArithmetic()
    {
        agv::Point2 a{3, 4};
        agv::Point2 b{1, 2};
        const bool sum_ok = (a + b) == agv::Point2{4, 6};
        const bool sub_ok = (a - b) == agv::Point2{2, 2};
        const bool dot_ok = a.dot(b) == 11;
        const bool cross_ok = a.cross(b) == 2;
        const bool len_ok = a.length() == 5.0;
        Check(sum_ok && sub_ok && dot_ok && cross_ok && len_ok, "Point2 arithmetic");
    }

    void TestCircleRoundTrip()
    {
        agv::Circle<int> src(agv::Point2{5, 6}, 7.5f);
        auto bytes = src.serializeToBytes();
        agv::Circle<int> dst(agv::Point2{0, 0}, 0.0f);
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool center_ok = dst.center().x == 5 && dst.center().y == 6;
        const bool radius_ok = dst.radius() == 7.5f;
        Check(size_ok && center_ok && radius_ok, "Circle serialize/load round-trip");
    }

    void TestShapeSemantics()
    {
        agv::Circle<float> circle(agv::Point2f{0.0f, 0.0f}, 2.0f);
        const bool circle_ok = circle.contains(agv::Point2f{1.0f, 1.0f}) && !circle.contains(agv::Point2f{3.0f, 0.0f});
        agv::Rect<int> rect(0, 0, 10, 20, 0.0f);
        const bool rect_ok = rect.contains(agv::Point2{5, 10}) && !rect.contains(agv::Point2{11, 5});
        const bool area_ok = rect.area() == 200.0;
        Check(circle_ok && rect_ok && area_ok, "shape semantics");
    }

    void TestPrimitivesRoundTrip()
    {
        agv::PointSet2 ps;
        ps.add(agv::Point2{1, 1});
        ps.add(agv::Point2{5, 3});
        auto ps_bytes = ps.serializeToBytes();
        agv::PointSet2 ps2;
        auto ps_used = ps2.loadBytes(ps_bytes.data(), ps_bytes.size());
        const bool ps_ok = ps_used == ps_bytes.size() && ps2.size() == 2 && ps2[1].x == 5;
        const bool bounds_ok = ps.bounds().width() == 4 && ps.bounds().height() == 2;

        agv::Text text;
        text.content = "hello";
        text.position = agv::Point2f{1.0f, 2.0f};
        text.font_size = 16.0f;
        auto text_bytes = text.serializeToBytes();
        agv::Text text2;
        auto text_used = text2.loadBytes(text_bytes.data(), text_bytes.size());
        const bool text_ok = text_used == text_bytes.size() && text2.content == "hello" && text2.position.x == 1.0f && text2.font_size == 16.0f;

        agv::Roi<int> roi(agv::Rect<int>(0, 0, 10, 10, 0.0f));
        auto roi_bytes = roi.serializeToBytes();
        agv::Roi<int> roi2;
        auto roi_used = roi2.loadBytes(roi_bytes.data(), roi_bytes.size());
        const bool roi_ok = roi_used == roi_bytes.size() && roi2.contains(agv::Point2{5, 5}) && !roi2.contains(agv::Point2{20, 5});

        Check(ps_ok && bounds_ok && text_ok && roi_ok, "primitives round-trip");
    }

    void TestProxyCombineVariadic()
    {
        agv::Point2 p1{1, 2};
        agv::Point2 p2{3, 4};
        agv::Point2 p3{5, 6};
        using combiner = agv::ProxyCombine<agv::Point2, agv::Point2, agv::Point2>;
        auto bytes = combiner::serializeToBytes(p1, p2, p3);
        agv::Point2 q1;
        agv::Point2 q2;
        agv::Point2 q3;
        auto used = combiner::loadBytes(bytes.data(), bytes.size(), q1, q2, q3);
        const bool ok = used == bytes.size() && q1 == p1 && q2 == p2 && q3 == p3;
        Check(ok, "ProxyCombine variadic (3 proxies)");
    }

    void TestElementProxySmallTypes()
    {
        agv::ElementProxy<bool> flag(true);
        auto flag_bytes = flag.serializeToBytes();
        agv::ElementProxy<bool> flag2;
        auto flag_used = flag2.loadBytes(flag_bytes.data(), flag_bytes.size());
        const bool bool_ok = flag_used == flag_bytes.size() && flag2.element();

        agv::ElementProxy<int16_t> small(int16_t{-1234});
        auto small_bytes = small.serializeToBytes();
        agv::ElementProxy<int16_t> small2;
        auto small_used = small2.loadBytes(small_bytes.data(), small_bytes.size());
        const bool i16_ok = small_used == small_bytes.size() && small2.element() == -1234;

        Check(bool_ok && i16_ok, "ElementProxy small types");
    }

    void TestWriteToSharedBuffer()
    {
        agv::Rect<int> rect(1, 2, 30, 40, 0.0f);
        agv::Circle<float> circle(agv::Point2f{5.0f, 6.0f}, 7.0f);
        agv::Text text;
        text.content = "abc";
        text.position = agv::Point2f{1.0f, 2.0f};

        agv::ByteBuffer buffer;
        agv::detail::ByteWriter writer(buffer);
        rect.writeTo(writer);
        circle.writeTo(writer);
        text.writeTo(writer);

        agv::Rect<int> rect2;
        agv::Circle<float> circle2;
        agv::Text text2;
        size_t offset = 0;
        auto used = rect2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool rect_ok = used > 0 && rect2.width() == 30;
        offset += used;
        used = circle2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool circle_ok = used > 0 && circle2.radius() == 7.0f;
        offset += used;
        used = text2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool text_ok = used > 0 && text2.content == "abc";
        offset += used;
        const bool all_consumed = offset == buffer.size();
        Check(rect_ok && circle_ok && text_ok && all_consumed, "writeTo shared buffer compose");
    }

    void TestDataSpecRoundTrip()
    {
        agv::core::DataSpec src = agv::core::DataSpec::StaticArray(agv::core::DataType::kFloat, 3);
        src.subtype = 9;
        auto bytes = src.serializeToBytes();
        agv::core::DataSpec dst;
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool fields_ok = dst.major_type == agv::core::DataType::kFloat && dst.subtype == 9 && dst.arry_size == 3;
        Check(size_ok && fields_ok, "DataSpec loadBytes writes back members");
    }

    void TestDataBufferStringBound()
    {
        // 定长为 2 的字符串缓冲写入 5 个元素，必须截断而不越界。
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kString, 2));
        agv::MultiStrings values = {"a", "b", "c", "d", "e"};
        buf.setStringValue(values);
        auto stored = buf.getAllStringValues();
        Check(stored.size() == 2, "DataBuffer fixed-size string write is bounded");
    }

    void TestMalformedVecInput()
    {
        // 只有 count 字段且声明超大元素数的畸形输入必须被拒绝（返回 0），不得超大分配。
        unsigned int huge_count = 0xFFFFFFFFu;
        agv::ByteBuffer malformed(sizeof(huge_count), agv::Byte{0});
        std::memcpy(malformed.data(), &huge_count, sizeof(huge_count));
        agv::VecProxy<int> proxy;
        auto used = proxy.loadBytes(malformed.data(), malformed.size());
        Check(used == 0, "VecProxy rejects malformed oversized count");
    }

    void TestGlobalVariableRoundTrip()
    {
        agv::core::GlobalVariable int_var(agv::core::GlobalVariable::DT_INT);
        int_var.setInt(20261125);
        auto int_bytes = int_var.serializeToBytes();
        agv::core::GlobalVariable int_dst(agv::core::GlobalVariable::DT_BOOLEAN);
        auto int_used = int_dst.loadBytes(int_bytes.data(), int_bytes.size());
        const bool int_ok = int_used == int_bytes.size() && int_dst.getIntValue() == 20261125;
        Check(int_ok, "GlobalVariable int serialize/load round-trip");

        agv::core::GlobalVariable str_var(agv::core::GlobalVariable::DT_STRING);
        str_var.setString("agile-vision");
        auto str_bytes = str_var.serializeToBytes();
        agv::core::GlobalVariable str_dst(agv::core::GlobalVariable::DT_INT);
        auto str_used = str_dst.loadBytes(str_bytes.data(), str_bytes.size());
        const bool str_ok = str_used == str_bytes.size() && str_dst.getStringValue() == "agile-vision";
        Check(str_ok, "GlobalVariable string serialize/load round-trip");

        agv::core::GlobalVariable bool_var(agv::core::GlobalVariable::DT_BOOLEAN);
        bool_var.setBool(true);
        auto bool_bytes = bool_var.serializeToBytes();
        agv::core::GlobalVariable bool_dst(agv::core::GlobalVariable::DT_FLOAT);
        auto bool_used = bool_dst.loadBytes(bool_bytes.data(), bool_bytes.size());
        const bool bool_ok = bool_used == bool_bytes.size() && bool_dst.getBoolValue() == true;
        Check(bool_ok, "GlobalVariable bool serialize/load round-trip");

        agv::core::GlobalVariable empty_var(agv::core::GlobalVariable::DT_FLOAT);
        const bool empty_ok = !empty_var.getFloatValue().has_value();
        Check(empty_ok, "GlobalVariable getter returns nullopt when value not set");
    }

    void TestGlobalVariableMalformed()
    {
        const unsigned int bad_type = 99;
        agv::ByteBuffer bad(sizeof(bad_type), agv::Byte{0});
        std::memcpy(bad.data(), &bad_type, sizeof(bad_type));
        agv::core::GlobalVariable var(agv::core::GlobalVariable::DT_INT);
        Check(var.loadBytes(bad.data(), bad.size()) == 0, "GlobalVariable rejects invalid data type");
        Check(var.loadBytes(bad.data(), 0) == 0, "GlobalVariable rejects truncated header");
        Check(var.loadBytes(nullptr, bad.size()) == 0, "GlobalVariable rejects null buffer");
    }

    // 可控结果的测试工具：记录执行次数，用于验证失败工具之后的工具仍会执行。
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

    agv::core::ExecutionScope MakeTestScope()
    {
        agv::core::ExecutionScope scope;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        return scope;
    }

    /// @brief 测试辅助：调用方自行实现的同步执行（commit + wait）；core 不再提供同步入口。
    bool RunProcessSync(agv::core::Engine& engine, agv::core::Process* process, agv::core::ExecutionScope& scope,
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

    bool RunProcessSync(agv::core::Process* process, agv::core::ProcessRunMode mode = agv::core::ProcessRunMode::kTopological)
    {
        agv::core::Engine engine(2);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        return RunProcessSync(engine, process, scope, mode);
    }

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

    void TestProcessRunControlInlineAndFind()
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
        Check(agv::core::process_run_control::RunAsync(&child, empty_scope) == agv::core::kNullId, "process_run_control rejects a scope without engine");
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
        Check(restored.alias() == "serialized", "Process alias survives round-trip");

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

    // 原子计数版：用于跨线程轮询子过程是否已执行。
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


    void TestToolboxLoopBreakEndToEnd()
    {
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(AGV_TOOLBOX_LOOP_PROCESS_FILE), "Toolbox loop-break: loop plugin loads");
        Check(factory.loadToolFile(AGV_TOOLBOX_BREAK_FILE), "Toolbox loop-break: break plugin loads");
        auto counter = std::make_shared<int>(0);
        auto body = std::make_shared<agv::core::Process>("toolbox-loopbreak-body");
        body->appendTool(std::make_unique<CountingTool>("toolbox-loopbreak-count", counter));
        auto break_tool = factory.createTool("break-tool", "toolbox-loopbreak-break");
        Check(break_tool != nullptr, "Toolbox loop-break: break tool created");
        if(break_tool == nullptr){
            return;
        }
        body->appendTool(std::move(break_tool));
        auto loop = factory.createTool("loop-process-tool", "toolbox-loopbreak-loop");
        Check(loop != nullptr, "Toolbox loop-break: loop tool created");
        if(loop == nullptr){
            return;
        }
        agv::core::Tool* loop_p = loop.get();
        agv::core::Process host("toolbox-loopbreak-host");
        host.appendChild(body);
        host.appendTool(std::move(loop));
        loop_p->setPropertyString("ProcessIID", body->iid());
        loop_p->setPropertyInt("MaxIterations", 5);
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(loop_p->run(scope), "Toolbox loop with break runs");
        Check(*counter == 1, "Toolbox break stops the loop after the first iteration");
    }

    void TestToolboxNestedLoopsBreakEndToEnd()
    {
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(AGV_TOOLBOX_LOOP_PROCESS_FILE), "Toolbox nested: loop plugin loads");
        Check(factory.loadToolFile(AGV_TOOLBOX_BREAK_FILE), "Toolbox nested: break plugin loads");

        auto inner_counter = std::make_shared<int>(0);
        auto inner_body = std::make_shared<agv::core::Process>("toolbox-inner-body");
        inner_body->appendTool(std::make_unique<CountingTool>("toolbox-inner-count", inner_counter));
        auto inner_break = factory.createTool("break-tool", "toolbox-inner-break");
        Check(inner_break != nullptr, "Toolbox nested: inner break created");
        if(inner_break == nullptr){
            return;
        }
        inner_body->appendTool(std::move(inner_break));

        auto inner_loop = factory.createTool("loop-process-tool", "toolbox-inner-loop");
        Check(inner_loop != nullptr, "Toolbox nested: inner loop created");
        if(inner_loop == nullptr){
            return;
        }
        agv::core::Tool* inner_loop_p = inner_loop.get();
        inner_loop_p->setPropertyString("ProcessIID", inner_body->iid());
        inner_loop_p->setPropertyInt("MaxIterations", 5);

        auto outer_counter = std::make_shared<int>(0);
        auto outer_body = std::make_shared<agv::core::Process>("toolbox-outer-body");
        outer_body->appendTool(std::move(inner_loop));
        outer_body->appendChild(inner_body);
        outer_body->appendTool(std::make_unique<CountingTool>("toolbox-outer-count", outer_counter));

        auto outer_loop = factory.createTool("loop-process-tool", "toolbox-outer-loop");
        Check(outer_loop != nullptr, "Toolbox nested: outer loop created");
        if(outer_loop == nullptr){
            return;
        }
        agv::core::Tool* outer_loop_p = outer_loop.get();
        outer_loop_p->setPropertyString("ProcessIID", outer_body->iid());
        outer_loop_p->setPropertyInt("MaxIterations", 2);

        agv::core::Process host("toolbox-outer-host");
        host.appendTool(std::move(outer_loop));
        host.appendChild(outer_body);

        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(outer_loop_p->run(scope), "Toolbox nested loops run");
        Check(*outer_counter == 2, "Toolbox outer loop is not stopped by the inner break");
        Check(*inner_counter == 2, "Toolbox inner loop breaks once per outer iteration");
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
        auto* spawn_p = spawn.get();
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
            tool_p->declareTestSinkPins({{"cfg", agv::core::DataSpec::SingleInt(), "cfg", true, false, IntDefault(9)}}),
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
        const bool little_ok = p[40] == 0x04 && p[41] == 0x03 && p[42] == 0x02 && p[43] == 0x01;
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
        const auto loaded = restored.getImageValue(0);
        const bool meta_ok = loaded.has_value() && loaded->pixel_format == img.pixel_format;
        const bool dims_ok = loaded.has_value() && loaded->width == 640 && loaded->height == 480;
        const bool size_ok = loaded.has_value() && loaded->planes[0].size == img.planes[0].size
            && loaded->planes[0].stride == img.planes[0].stride;
        Check(
            used == bytes.size() && meta_ok && dims_ok && size_ok && loaded->planes[0].data == nullptr,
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
        const auto got = buf.getImageValue(0);
        Check(got.has_value() && got->pixel_format == static_cast<uint16_t>(agv::PixelFormat::kRGB888)
                  && got->width == 4 && got->height == 3
                  && got->planes[0].stride == 16 && got->planes[0].size == 48,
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
        const auto restored = dst.getImageValue(0);
        Check(used == block.size() && restored.has_value()
                  && restored->width == 2 && restored->height == 2
                  && restored->pixel_format == static_cast<uint16_t>(agv::PixelFormat::kRGB888)
                  && restored->planes[0].data != nullptr,
            "loadImagePixels restores descriptor and pixels");
        const agv::Byte* first = nullptr;
        if(restored.has_value() && restored->planes[0].data != nullptr){
            first = static_cast<const agv::Byte*>(restored->planes[0].data);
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
        Check(agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiV1), "Tool ABI accepts legacy v1");
        Check(agv::core::IsToolAbiVersionSupported(agv::core::kToolAbiV3), "Tool ABI accepts v3");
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
        Check(first.alias == "source" && first.optional && !first.deprecated, "Pin flags survive copy");
        // 立即拷贝语义：插件可复用 C 缓冲，已拷贝的 C++ 对象不受影响。
        c_pins[0].key = "mutated";
        Check(meta.pins[0].key == "in", "Copied metadata is detached from C buffer");
        // 元数据只描述输入/输出：旧版 kProp=2 之类的值必须被拒绝。
        c_pins[0].pin_type = 2;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects non-direction pin type");
        c_pins[0].pin_type = static_cast<int32_t>(agv::core::PinDirection::kIn);
        // 非法/未赋值的数据类型必须被拒绝（0 为 kInvalidDataType）。
        c_pins[0].data_type = 0;
        Check(!agv::core::CopyToolMetadata(&c_meta, &meta), "Metadata rejects invalid data type");
        c_pins[0].data_type = static_cast<int32_t>(agv::core::DataType::kFloat);

        // v3：属性清单同样立即拷贝，并带独立上限与空指针校验。
        agv::core::PropertyMetaC c_props[1] = {};
        c_props[0].key = "gain";
        c_props[0].data_type = static_cast<int32_t>(agv::core::DataType::kFloat);
        c_props[0].array_size = 2;
        c_props[0].alias = "gain alias";
        c_meta.property_count = 1;
        c_meta.properties = c_props;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta), "C ABI property metadata copies");
        Check(meta.properties.size() == 1 && meta.properties[0].key == "gain", "Property key survives copy");
        Check(meta.properties[0].data_type == agv::core::DataType::kFloat && meta.properties[0].array_size == 2, "Property spec survives copy");
        Check(meta.properties[0].alias == "gain alias", "Property alias survives copy");
        // v2 结构体不含属性字段：低版本必须忽略扩展区，不能越界读取。
        c_meta.abi_version = agv::core::kToolAbiV2;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta) && meta.properties.empty(), "v2 metadata ignores property fields");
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
        // v3 结构体里没有该字段：降版本后必须忽略，不能越界读取。
        c_meta.abi_version = agv::core::kToolAbiV3;
        Check(agv::core::CopyToolMetadata(&c_meta, &meta) && meta.properties[0].default_text.empty(), "v3 metadata ignores property defaults");
        c_meta.abi_version = agv::core::kToolAbiCurrent;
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

    void TestPluginLoadEndToEnd()
    {
        // 端到端覆盖插件链路：LoadLibrary → 符号解析 → ABI 协商 → 元数据拷贝 → 建实例 → 卸载。
        const std::string plugin_path = AGV_SAMPLE_TOOL_FILE;
        const std::string clsid = "3f5c9a41-6d2b-4e87-9a10-7c8d5e2f4b63";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Sample plugin .agvt loads");
        Check(factory.getToolAbiVersion(clsid) == agv::core::kToolAbiCurrent, "Plugin negotiates current ABI");
        Check(factory.getToolLayoutVersion(clsid) == agv::core::kToolLayoutVersion, "Plugin layout version matches host");
        Check(factory.getToolLayoutVersion("missing") == 0, "Unknown tool reports zero layout version");

        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Plugin metadata is discoverable");
        Check(meta.name == "Constant Int Tool", "Plugin metadata carries display name");
        Check(meta.pins.size() == 2 && meta.properties.size() == 1, "Plugin metadata lists pins and properties");
        Check(!meta.properties.empty() && meta.properties[0].key == "Value", "Plugin property metadata survives copy");
        Check(!meta.properties.empty() && meta.properties[0].default_text == "7", "Plugin exposes property default text");

        auto tool = factory.createTool(clsid, "plugin-tool");
        Check(tool != nullptr, "Plugin creates tool instance");
        Check(tool != nullptr && tool->propertyInt("Value").value_or(-1) == 7, "Plugin declares default property value");
        if(tool != nullptr){
            Check(!tool->setPropertyInt("Value", -1), "Plugin validator rejects negative value");
            Check(tool->propertyInt("Value").value_or(-1) == 7, "Plugin keeps value after rejected write");
            Check(tool->setPropertyInt("Value", 42), "Plugin property accepts write");
            Check(tool->run(), "Plugin tool runs");
            // 非 const 的 getSourcePin 是 protected（只允许工具自己写输出），测试走 const 视图。
            const agv::core::Tool& tool_ref = *tool;
            const auto* out_pin = tool_ref.getSourcePin("Out");
            Check(out_pin != nullptr && out_pin->dataBuffer().getIntValue().value_or(-1) == 42, "Plugin tool writes computed output");
        }

        // 未导出布局版本的插件（旧 SDK 编译）必须在加载期被拒绝，而不是等到调用虚函数时崩溃。
        agv::core::ToolFactory legacy_factory;
        Check(!legacy_factory.loadToolFile(AGV_SAMPLE_TOOL_LEGACY_FILE), "Plugin without layout version is rejected");

        // 卸载 DLL 后已创建的实例仍须可用：删除器捕获了 loader 的 shared_ptr。
        factory.unloadToolFile(plugin_path);
        Check(tool != nullptr && tool->run(), "Tool stays usable after plugin unload");
        tool.reset();
        factory.unloadAll();
    }

    void TestToolFactoryMetadataDiscovery()
    {
        auto tool = std::make_unique<TestTool>("meta-probe", true);
        auto* tool_p = tool.get();
        const auto spec = agv::core::DataSpec::StaticArray(agv::core::DataType::kFloat, 2);
        tool_p->addTestSinkPin("in", std::make_shared<agv::core::SinkPin>(spec));
        tool_p->declareTestProperty("gain", spec);
        const auto reflected = tool_p->pinMetadata();
        // 固定夹具布局：Status + in + out 三个引脚；属性 gain 不应出现在引脚反射里。
        Check(reflected.size() == 3, "Pin reflection excludes properties");
        bool has_input = false;
        bool has_output = false;
        for(const auto& pin : reflected){
            has_input = has_input || pin.direction == agv::core::PinDirection::kIn;
            has_output = has_output || pin.direction == agv::core::PinDirection::kOut;
        }
        const auto reflected_props = tool_p->propertyMetadata();
        Check(
            has_input && has_output && reflected_props.size() == 1 && reflected_props.front().key == "gain",
            "Reflected metadata covers pins and properties separately"
        );

        agv::core::ToolFactory factory;
        factory.registerCreator(
            "test-tool",
            [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }
        );
        agv::core::ToolMetadata discovered;
        Check(factory.getToolMeta("test-tool", &discovered), "Factory discovers metadata via temporary instance");
        Check(discovered.clsid == "test-tool" && !discovered.pins.empty(), "Discovered metadata has identity and pins");
        Check(factory.getToolAbiVersion("test-tool") == agv::core::kToolAbiCurrent, "Registered tool reports current ABI");
        Check(factory.getToolAbiVersion("missing") == 0, "Unknown tool reports zero ABI");

        agv::core::ToolMetadata explicit_meta;
        explicit_meta.name = "explicit name";
        explicit_meta.pins.push_back(reflected.front());
        Check(factory.registerMetadata("test-tool", explicit_meta), "Factory accepts explicit metadata");
        agv::core::ToolMetadata queried;
        Check(factory.getToolMeta("test-tool", &queried), "Factory returns explicit metadata");
        Check(queried.name == "explicit name" && queried.clsid == "test-tool", "Explicit metadata overrides reflection");
        const auto all_metas = factory.getAllToolMetas();
        Check(all_metas.size() == 1, "Factory enumerates unique tool metadata");
    }

    void TestToolboxPluginEndToEnd()
    {
        // 端到端覆盖 agv_toolbox 逻辑插件：加载 → ABI/元数据 → 建实例 → 连接 Condition → 运行 Then/Else 分支。
        const std::string plugin_path = AGV_TOOLBOX_CONDITION_FILE;
        const std::string clsid = "condition-process-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox condition plugin loads");
        Check(factory.getToolAbiVersion(clsid) == agv::core::kToolAbiCurrent, "Toolbox plugin negotiates current ABI");
        Check(factory.getToolLayoutVersion(clsid) == agv::core::kToolLayoutVersion, "Toolbox plugin layout version matches host");

        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox plugin metadata discoverable");
        Check(meta.name == "Condition Process Tool", "Toolbox plugin exposes display name");
        Check(meta.pins.size() == 2 && meta.pins[0].key == "Status" && meta.pins[1].key == "Condition", "Toolbox plugin exposes pin metadata");
        Check(meta.properties.size() == 2, "Toolbox plugin exposes property metadata");

        auto tool = factory.createTool(clsid, "toolbox-condition");
        Check(tool != nullptr, "Toolbox plugin creates tool instance");
        if(tool == nullptr){
            return;
        }
        agv::core::Tool* tool_p = tool.get();

        auto then_counter = std::make_shared<int>(0);
        auto else_counter = std::make_shared<int>(0);
        auto then_process = std::make_shared<agv::core::Process>("toolbox-then");
        then_process->appendTool(std::make_unique<CountingTool>("toolbox-then-count", then_counter));
        auto else_process = std::make_shared<agv::core::Process>("toolbox-else");
        else_process->appendTool(std::make_unique<CountingTool>("toolbox-else-count", else_counter));
        agv::core::Process host("toolbox-condition-host");
        host.appendChild(then_process);
        host.appendChild(else_process);
        host.appendTool(std::move(tool));
        tool_p->setPropertyString("ThenProcessIID", then_process->iid());
        tool_p->setPropertyString("ElseProcessIID", else_process->iid());

        auto producer = std::make_unique<TestTool>("toolbox-condition-source", true);
        auto* producer_p = producer.get();
        producer_p->sourcePin("out")->mutableDataBuffer().setIntValue(1);
        Check(tool_p->connect("Condition", producer_p->sourcePin("out")), "Toolbox condition pin bound");
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(tool_p->run(scope), "Toolbox condition true runs Then");
        Check(*then_counter == 1 && *else_counter == 0, "Toolbox Then branch selected");
        producer_p->sourcePin("out")->mutableDataBuffer().setIntValue(0);
        Check(tool_p->run(scope), "Toolbox condition false runs Else");
        Check(*then_counter == 1 && *else_counter == 1, "Toolbox Else branch selected");
        tool_p->connect("Condition", nullptr);
    }

    void TestToolboxStringProcessEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_STRING_PROCESS_FILE;
        const std::string clsid = "6A571A8E-4C5B-4500-A5E7-6CB506DB1BDF";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox string-process plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox string-process metadata discoverable");
        Check(meta.name == "String Process Tool" && meta.pins.size() == 2 && meta.properties.size() == 3, "Toolbox string-process metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-string");
        Check(tool != nullptr, "Toolbox string-process creates tool");
        if(tool != nullptr){
            // ReferenceString 未绑定即运行：走错误路径，顺带覆盖构造期的引脚/属性声明。
            Check(!tool->run(), "Toolbox string-process fails without reference");
        }
    }

    void TestToolboxWaitProcessEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_WAIT_PROCESS_FILE;
        const std::string clsid = "70eec671-9f3c-4b15-ad7a-c38b44c4c7da";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox wait-process plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox wait-process metadata discoverable");
        Check(meta.pins.size() == 1 && meta.properties.size() == 2, "Toolbox wait-process metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-wait");
        Check(tool != nullptr, "Toolbox wait-process creates tool");
        if(tool != nullptr){
            Check(tool->propertyFloat("MaxWaitTimeSeconds").value_or(-1.0f) == 2.0f, "Toolbox wait-process default timeout");
            Check(tool->run(), "Toolbox wait-process passes with empty iid list");
        }
    }

    void TestToolboxSyncProcedureEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_SYNC_PROCEDURE_FILE;
        const std::string clsid = "sync-procedure-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox sync-procedure plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox sync-procedure metadata discoverable");
        Check(meta.pins.size() == 1 && meta.properties.empty(), "Toolbox sync-procedure metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-sync");
        Check(tool != nullptr, "Toolbox sync-procedure creates tool");
        if(tool != nullptr){
            Check(tool->run(), "Toolbox sync-procedure stub runs");
        }
    }

    void TestToolboxLoopProcessEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_LOOP_PROCESS_FILE;
        const std::string clsid = "loop-process-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox loop-process plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox loop-process metadata discoverable");
        Check(meta.pins.size() == 3 && meta.properties.size() == 2, "Toolbox loop-process metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-loop");
        Check(tool != nullptr, "Toolbox loop-process creates tool");
        if(tool == nullptr){
            return;
        }
        agv::core::Tool* tool_p = tool.get();
        auto counter = std::make_shared<int>(0);
        auto body = std::make_shared<agv::core::Process>("toolbox-loop-body");
        body->appendTool(std::make_unique<CountingTool>("toolbox-loop-count", counter));
        agv::core::Process host("toolbox-loop-host");
        host.appendChild(body);
        host.appendTool(std::move(tool));
        tool_p->setPropertyString("ProcessIID", body->iid());
        tool_p->setPropertyInt("MaxIterations", 3);
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(tool_p->run(scope), "Toolbox loop runs");
        Check(*counter == 3, "Toolbox loop body runs MaxIterations times");
    }

    void TestToolboxBreakEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_BREAK_FILE;
        const std::string clsid = "break-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox break plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox break metadata discoverable");
        Check(meta.pins.size() == 1 && meta.properties.empty(), "Toolbox break metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-break");
        Check(tool != nullptr, "Toolbox break creates tool");
        if(tool != nullptr){
            auto scope = MakeTestScope();
            Check(!tool->run(scope), "Toolbox break outside a loop fails");
        }
    }

    void TestToolboxBranchProcessEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_BRANCH_PROCESS_FILE;
        const std::string clsid = "branch-process-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox branch-process plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox branch-process metadata discoverable");
        Check(meta.pins.size() == 2 && meta.properties.size() == 1, "Toolbox branch-process metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-branch");
        Check(tool != nullptr, "Toolbox branch-process creates tool");
        if(tool == nullptr){
            return;
        }
        agv::core::Tool* tool_p = tool.get();
        auto first_counter = std::make_shared<int>(0);
        auto second_counter = std::make_shared<int>(0);
        auto first = std::make_shared<agv::core::Process>("toolbox-branch-first");
        first->appendTool(std::make_unique<CountingTool>("toolbox-branch-first-count", first_counter));
        auto second = std::make_shared<agv::core::Process>("toolbox-branch-second");
        second->appendTool(std::make_unique<CountingTool>("toolbox-branch-second-count", second_counter));
        agv::core::Process host("toolbox-branch-host");
        host.appendChild(first);
        host.appendChild(second);
        host.appendTool(std::move(tool));
        tool_p->setPropertyStrings("BranchProcessIIDList", {first->iid(), second->iid()});
        auto producer = std::make_unique<TestTool>("toolbox-branch-source", true);
        auto* producer_p = producer.get();
        producer_p->sourcePin("out")->mutableDataBuffer().setIntValue(0);
        Check(tool_p->connect("BranchSelector", producer_p->sourcePin("out")), "Toolbox branch selector bound");
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(tool_p->run(scope), "Toolbox branch 0 runs");
        Check(*first_counter == 1 && *second_counter == 0, "Toolbox branch 0 selects first child");
        producer_p->sourcePin("out")->mutableDataBuffer().setIntValue(1);
        Check(tool_p->run(scope), "Toolbox branch 1 runs");
        Check(*first_counter == 1 && *second_counter == 1, "Toolbox branch 1 selects second child");
        producer_p->sourcePin("out")->mutableDataBuffer().setIntValue(2);
        Check(!tool_p->run(scope), "Toolbox out-of-range branch selector fails");
    }

    void TestToolFactoryClsidConflicts()
    {
        const std::string clsid = "3f5c9a41-6d2b-4e87-9a10-7c8d5e2f4b63";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(AGV_SAMPLE_TOOL_FILE), "Sample plugin loads for clsid conflict test");
        Check(
            !factory.registerCreator(clsid, [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }),
            "registerCreator rejects a clsid already loaded from plugin"
        );

        agv::core::ToolFactory factory2;
        Check(
            factory2.registerCreator(clsid, [](const std::string& iid){
                return agv::core::MakeTool<TestTool>(iid, true);
            }),
            "Creator registered before plugin load"
        );
        Check(!factory2.loadToolFile(AGV_SAMPLE_TOOL_FILE), "Plugin load rejects a clsid already registered in-process");
    }

    void TestToolFactoryConcurrentCreate()
    {
        agv::core::ToolFactory factory;
        Check(
            factory.registerCreator("concurrent-factory-tool", [](const std::string& iid){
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
                    auto tool = factory.createTool("concurrent-factory-tool", "cf-" + std::to_string(t) + "-" + std::to_string(i));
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

    void TestToolboxAsyncProcessEndToEnd()
    {
        const std::string plugin_path = AGV_TOOLBOX_ASYNC_PROCESS_FILE;
        const std::string clsid = "async-process-tool";
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(plugin_path), "Toolbox async-process plugin loads");
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Toolbox async-process metadata discoverable");
        Check(meta.pins.size() == 1 && meta.properties.size() == 1, "Toolbox async-process metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-async");
        Check(tool != nullptr, "Toolbox async-process creates tool");
        if(tool == nullptr){
            return;
        }
        agv::core::Tool* tool_p = tool.get();
        auto counter = std::make_shared<std::atomic<int>>(0);
        auto child = std::make_shared<agv::core::Process>("toolbox-async-child");
        child->appendTool(std::make_unique<AtomicCountingTool>("toolbox-async-count", counter));
        agv::core::Process host("toolbox-async-host");
        host.appendChild(child);
        host.appendTool(std::move(tool));
        tool_p->setPropertyString("ProcessIID", child->iid());
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(RunProcessSync(engine, &host, scope), "Toolbox host with async tool runs");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while(counter->load() == 0 && std::chrono::steady_clock::now() < deadline){
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        Check(counter->load() == 1, "Toolbox async child submitted and ran once");
    }

}

int main()
{
    TestLineRoundTrip();
    TestPointArithmetic();
    TestCircleRoundTrip();
    TestShapeSemantics();
    TestPrimitivesRoundTrip();
    TestProxyCombineVariadic();
    TestElementProxySmallTypes();
    TestWriteToSharedBuffer();
    TestDataSpecRoundTrip();
    TestDataBufferStringBound();
    TestMalformedVecInput();
    TestGlobalVariableRoundTrip();
    TestGlobalVariableMalformed();
    TestProcessRunsAllToolsOnFailure();
    TestDataflowCycleDetection();
    TestTopologicalOrder();
    TestTopologicalSortRejectsCycle();
    TestProcessRunControlInlineAndFind();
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
    TestToolFactoryMetadataDiscovery();
    TestPropertyDefaultAndReset();
    TestPropertyValidationAndNotification();
    TestPropertyOpaqueState();
    TestPluginLoadEndToEnd();
    TestToolboxPluginEndToEnd();
    TestToolboxStringProcessEndToEnd();
    TestToolboxWaitProcessEndToEnd();
    TestToolboxSyncProcedureEndToEnd();
    TestToolboxLoopProcessEndToEnd();
    TestToolboxBreakEndToEnd();
    TestToolboxBranchProcessEndToEnd();
    TestToolboxAsyncProcessEndToEnd();
    TestToolboxLoopBreakEndToEnd();
    TestToolboxNestedLoopsBreakEndToEnd();
    TestToolFactoryClsidConflicts();
    TestToolFactoryConcurrentCreate();
    if(stFailures != 0){
        std::printf("SMOKE TEST FAILED: %d case(s)\n", stFailures);
        return 1;
    }
    std::printf("SMOKE TEST PASSED\n");
    return 0;
}
