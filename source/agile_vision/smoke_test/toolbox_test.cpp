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


    void TestPluginBoundaryFixtures()
    {
        const std::string clsid = "3f5c9a41-6d2b-4e87-9a10-7c8d5e2f4b63";
        agv::core::ToolFactory empty_factory;
        Check(!empty_factory.loadToolFile(AGV_SAMPLE_TOOL_EMPTY_CLSID_FILE), "Plugin with empty cls id is rejected");
        Check(empty_factory.getAllToolMetas().empty(), "Empty-clsid plugin leaves no metadata");
        agv::core::ToolFactory throwing_clsid_factory;
        Check(!throwing_clsid_factory.loadToolFile(AGV_SAMPLE_TOOL_THROWING_CLSID_FILE), "Throwing GetToolClsID plugin load is rejected");
        agv::core::ToolFactory throwing_create_factory;
        Check(!throwing_create_factory.loadToolFile(AGV_SAMPLE_TOOL_THROWING_CREATE_FILE), "Throwing creator during probe is rejected");
        agv::core::ToolFactory null_create_factory;
        Check(!null_create_factory.loadToolFile(AGV_SAMPLE_TOOL_NULL_CREATE_FILE), "Creator returning null during probe is rejected");
        agv::core::ToolFactory throwing_destroy_factory;
        Check(throwing_destroy_factory.loadToolFile(AGV_SAMPLE_TOOL_THROWING_DESTROY_FILE),
            "Throwing destroy callback does not crash plugin load");
        auto tool = throwing_destroy_factory.createTool(clsid, "throwing-destroy-tool");
        Check(tool != nullptr, "Destroy-throwing plugin creates a tool instance");
        tool.reset();
        Check(throwing_destroy_factory.createTool("missing-clsid", "no-tool") == nullptr, "Unknown clsid is rejected after fixture load");
        throwing_destroy_factory.unloadAll();
    }


    void TestPluginNoStaticMetadataReflection()
    {
        agv::core::ToolFactory factory;
        Check(factory.loadToolFile(AGV_SAMPLE_TOOL_NO_STATIC_META_FILE),
            "Plugin without GetToolMeta loads through probe reflection");
        const std::string clsid = "3f5c9a41-6d2b-4e87-9a10-7c8d5e2f4b63";
        agv::core::ToolMetadata meta;
        Check(factory.getToolMeta(clsid, &meta), "Probe-reflected metadata is discoverable");
        Check(meta.name == "Constant Int Tool", "Probe-reflected metadata keeps the display name");
        Check(meta.pins.size() == 2 && meta.properties.size() == 1, "Probe-reflected metadata carries pins and properties");
        Check(!meta.properties.empty() && meta.properties[0].key == "Value" && meta.properties[0].default_text == "7",
            "Probe-reflected metadata carries the property default");
        auto tool = factory.createTool(clsid, "no-static-meta-tool");
        Check(tool != nullptr, "Plugin without GetToolMeta creates tool instances");
        Check(tool != nullptr && tool->propertyInt("Value").value_or(-1) == 7,
            "Probe-reflected plugin keeps constructor defaults");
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
        Check(meta.pins.size() == 1 && meta.properties.size() == 1, "Toolbox sync-procedure metadata shape");
        auto tool = factory.createTool(clsid, "toolbox-sync");
        Check(tool != nullptr, "Toolbox sync-procedure creates tool");
        if(tool == nullptr){
            return;
        }
        Check(tool->propertyString("ProcessIID").value_or("") == "", "Toolbox sync-procedure ProcessIID defaults empty");
        Check(!tool->run(), "Toolbox sync-procedure rejects run without host process");
        auto counter = std::make_shared<int>(0);
        auto child = std::make_shared<agv::core::Process>("toolbox-sync-child");
        child->appendTool(std::make_unique<CountingTool>("toolbox-sync-count", counter));
        agv::core::Process host("toolbox-sync-host");
        host.appendChild(child);
        auto* tool_p = tool.get();
        host.appendTool(std::move(tool));
        tool_p->setPropertyString("ProcessIID", child->iid());
        agv::core::Engine engine(1);
        auto scope = MakeTestScope();
        scope.engine = &engine;
        Check(tool_p->run(scope), "Toolbox sync-procedure runs child inline");
        Check(*counter == 1, "Toolbox sync-procedure runs direct child once");
        Check(!tool_p->run(), "Toolbox sync-procedure rejects a run without an engine");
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
    TestToolboxLoopBreakEndToEnd();
    TestToolboxNestedLoopsBreakEndToEnd();
    TestPluginLoadEndToEnd();
    TestPluginBoundaryFixtures();
    TestPluginNoStaticMetadataReflection();
    TestToolFactoryMetadataDiscovery();
    TestToolboxPluginEndToEnd();
    TestToolboxStringProcessEndToEnd();
    TestToolboxWaitProcessEndToEnd();
    TestToolboxSyncProcedureEndToEnd();
    TestToolboxLoopProcessEndToEnd();
    TestToolboxBreakEndToEnd();
    TestToolboxBranchProcessEndToEnd();
    TestToolFactoryClsidConflicts();
    TestToolboxAsyncProcessEndToEnd();
    if(gFailures != 0){
        std::printf("TOOLBOX TEST FAILED: %d case(s)\n", gFailures);
        return 1;
    }
    std::printf("TOOLBOX TEST PASSED\n");
    return 0;
}
