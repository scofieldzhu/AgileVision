/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_document.cpp  
 *   Copyright (c) 2024-2024 scofieldzhu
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

#include "studio_document.h"
#include "studio_tool.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/procedure.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/solution.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <cstddef>
#include <cstdio>

namespace agv::studio {

    namespace
    {
        constexpr int kNodeWidth = 104;
        constexpr int kNodeHeight = 58;
        constexpr int kCanvasWidth = 760;
        constexpr int kCanvasHeight = 340;

        struct SeedNode
        {
            ToolKind kind;
            const char* iid;
            const char* name;
            int x;
            int y;
        };

        const SeedNode kDefaultNodes[] = {
            {ToolKind::kCapture, "n1", "CAPTURE_01", 16, 110},
            {ToolKind::kLocate, "n2", "LOCATE_01", 158, 110},
            {ToolKind::kMeasure, "n3", "MEASURE_01", 302, 38},
            {ToolKind::kDefect, "n4", "DEFECT_01", 302, 176},
            {ToolKind::kLogic, "n5", "LOGIC_01", 448, 110},
            {ToolKind::kOutput, "n6", "OUTPUT_01", 596, 110},
        };

        int ClampInt(int value, int low, int high)
        {
            return value < low ? low : (value > high ? high : value);
        }
    }

    void FrameSimulator::beginFrame()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.frame = ++frame_counter_;
        result_.valid = true;
        result_.ok = true;
        result_.score = 0.0;
        result_.x = 320;
        result_.y = 142;
        result_.defects = 0;
        result_.width = 12.04;
        result_.elapsed_ms = 23.4;
    }

    void FrameSimulator::finishFrame()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.elapsed_ms = 22.0 + nextUnit() * 3.0;
    }

    double FrameSimulator::nextUnit()
    {
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        return dist(rng_);
    }

    void FrameSimulator::onLocate()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.score = 0.93 + nextUnit() * 0.06;
        result_.x = 320 + static_cast<int>(nextUnit() * 13.0);
        result_.y = 138 + static_cast<int>(nextUnit() * 9.0);
    }

    void FrameSimulator::onMeasure()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.width = 11.9 + nextUnit() * 0.3;
    }

    void FrameSimulator::onDefect()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.defects = nextUnit() < 0.12 ? 1 : 0;
    }

    void FrameSimulator::onLogic()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_.ok = (result_.score >= 0.85) && (result_.defects == 0);
    }

    FrameResult FrameSimulator::result() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return result_;
    }

    StudioDocument::StudioDocument()
    {
        initializeFactory();
        buildDefaultProject();
    }

    StudioDocument::~StudioDocument()
    {
        clear();
    }

    void StudioDocument::initializeFactory()
    {
        for(const auto& schema : ToolSchemas()){
            const ToolKind kind = schema.kind;
            factory_.registerCreator(schema.clsid, [this, kind](const std::string& iid){
                return std::make_shared<StudioTool>(kind, iid, &simulator_);
            });
            agv::core::ToolMetadata metadata;
            metadata.clsid = schema.clsid;
            metadata.name = schema.display_name;
            factory_.registerMetadata(schema.clsid, std::move(metadata));
        }
    }

    void StudioDocument::clear()
    {
        process_ = nullptr;
        procedure_ = nullptr;
        solution_.reset();
        iid_seed_ = 0;
    }

    void StudioDocument::buildDefaultProject()
    {
        clear();
        solution_ = std::make_unique<agv::core::Solution>(2);
        procedure_ = solution_->createProcedure("procedure_main");
        if(procedure_ == nullptr){
            return;
        }
        process_ = procedure_->mutableRoot();
        for(const auto& seed : kDefaultNodes){
            const ToolSchema* schema = FindSchema(seed.kind);
            if(schema == nullptr){
                continue;
            }
            auto tool = createTool(*schema, seed.iid, seed.x, seed.y);
            if(tool != nullptr){
                tool->setName(seed.name);
            }
        }
        const int links[][2] = {{0, 1}, {1, 2}, {1, 3}, {2, 4}, {3, 4}, {4, 5}};
        for(const auto& link : links){
            connectByIndex(link[0], link[1]);
        }
    }

    void StudioDocument::buildBlankProject()
    {
        clear();
        solution_ = std::make_unique<agv::core::Solution>(2);
        procedure_ = solution_->createProcedure("procedure_main");
        if(procedure_ == nullptr){
            return;
        }
        process_ = procedure_->mutableRoot();
        const ToolSchema* capture = FindSchema(ToolKind::kCapture);
        const ToolSchema* output = FindSchema(ToolKind::kOutput);
        if(capture == nullptr || output == nullptr){
            return;
        }
        auto source = addTool(*capture, 64, 120);
        auto sink = addTool(*output, 420, 120);
        if(source != nullptr && sink != nullptr){
            connectTools(source->iid(), sink->iid());
        }
    }

    agv::core::Process* StudioDocument::process() const
    {
        return process_;
    }

    std::vector<agv::core::Tool*> StudioDocument::tools() const
    {
        std::vector<agv::core::Tool*> list;
        if(process_ == nullptr){
            return list;
        }
        for(auto it = process_->begin(); it != process_->end(); ++it){
            list.push_back(it->get());
        }
        return list;
    }

    agv::core::Tool* StudioDocument::findTool(const std::string& iid) const
    {
        if(process_ == nullptr){
            return nullptr;
        }
        for(auto it = process_->begin(); it != process_->end(); ++it){
            if((*it)->iid() == iid){
                return it->get();
            }
        }
        return nullptr;
    }

    std::string StudioDocument::uniqueName(const std::string& prefix) const
    {
        int index = 1;
        while(true){
            char buffer[64] = {0};
            std::snprintf(buffer, sizeof(buffer), "%s_%02d", prefix.c_str(), index);
            bool used = false;
            for(const auto* tool : tools()){
                if(tool->name() == buffer){
                    used = true;
                    break;
                }
            }
            if(!used){
                return buffer;
            }
            ++index;
        }
    }

    agv::core::ToolSPtr StudioDocument::createTool(const ToolSchema& schema, const std::string& iid, int x, int y)
    {
        if(process_ == nullptr){
            return nullptr;
        }
        auto tool = std::make_shared<StudioTool>(schema.kind, iid, &simulator_);
        tool->setPropertyInt("ui.x", ClampInt(x, 0, kCanvasWidth - kNodeWidth));
        tool->setPropertyInt("ui.y", ClampInt(y, 0, kCanvasHeight - kNodeHeight));
        tool->setPropertyString("ui.title", agv::String());
        tool->setName(uniqueName(schema.sub_prefix));
        process_->appendTool(tool);
        // appendTool 只接受 shared_ptr，这里返回同一实例的弱化引用供调用方补名字。
        return tool;
    }

    agv::core::ToolSPtr StudioDocument::addTool(const ToolSchema& schema, int x, int y)
    {
        if(process_ == nullptr){
            return nullptr;
        }
        std::string iid;
        ++iid_seed_;
        iid = "t" + std::to_string(iid_seed_);
        while(findTool(iid) != nullptr){
            ++iid_seed_;
            iid = "t" + std::to_string(iid_seed_);
        }
        return createTool(schema, iid, x, y);
    }

    void StudioDocument::removeTool(const std::string& iid)
    {
        agv::core::Tool* tool = findTool(iid);
        if(process_ == nullptr || tool == nullptr){
            return;
        }
        process_->removeTool(tool);
    }

    bool StudioDocument::connectTools(const std::string& from_id, const std::string& to_id)
    {
        agv::core::Tool* source_tool = findTool(from_id);
        agv::core::Tool* sink_tool = findTool(to_id);
        if(source_tool == nullptr || sink_tool == nullptr || source_tool == sink_tool){
            return false;
        }
        // 引脚访问走 const 重载：非 const 重载是 protected，只供 Tool 子类使用。
        const auto* const_source = static_cast<const agv::core::Tool*>(source_tool);
        const agv::core::SourcePin* output = const_source->getSourcePin("Out");
        if(output == nullptr){
            return false;
        }
        const auto* const_sink = static_cast<const agv::core::Tool*>(sink_tool);
        for(const char* key : {"In", "In2"}){
            const agv::core::SinkPin* sink = const_sink->getSinkPin(key);
            if(sink != nullptr && sink->source() == nullptr){
                // 框架公开的 connect 需要可变源引脚；源工具生命周期由 Process 保证，与 TopologyCodec 同法。
                return sink_tool->connect(key, const_cast<agv::core::SourcePin*>(output));
            }
        }
        return false;
    }

    void StudioDocument::disconnectTools(const std::string& from_id, const std::string& to_id)
    {
        agv::core::Tool* source_tool = findTool(from_id);
        agv::core::Tool* sink_tool = findTool(to_id);
        if(source_tool == nullptr || sink_tool == nullptr){
            return;
        }
        const auto* const_sink = static_cast<const agv::core::Tool*>(sink_tool);
        for(const char* key : {"In", "In2"}){
            const agv::core::SinkPin* sink = const_sink->getSinkPin(key);
            if(sink != nullptr && sink->source() != nullptr && sink->source()->desc().owner == source_tool){
                sink_tool->connect(key, nullptr);
            }
        }
    }

    void StudioDocument::connectByIndex(int from_index, int to_index)
    {
        const auto list = tools();
        if(from_index < 0 || to_index < 0 || from_index >= static_cast<int>(list.size()) || to_index >= static_cast<int>(list.size())){
            return;
        }
        connectTools(list[from_index]->iid(), list[to_index]->iid());
    }

    bool StudioDocument::runFrame()
    {
        if(process_ == nullptr){
            return false;
        }
        simulator_.beginFrame();
        agv::core::ExecutionScope scope;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        const bool ok = process_->run(scope);
        simulator_.finishFrame();
        return ok;
    }

    FrameResult StudioDocument::lastFrame() const
    {
        return simulator_.result();
    }

    QByteArray StudioDocument::serialize() const
    {
        if(process_ == nullptr){
            return QByteArray();
        }
        const agv::ByteBuffer buffer = process_->serializeToBytes();
        return QByteArray(reinterpret_cast<const char*>(buffer.data()), static_cast<int>(buffer.size()));
    }

    bool StudioDocument::load(const QByteArray& data)
    {
        if(process_ == nullptr || data.isEmpty()){
            return false;
        }
        const auto* bytes = reinterpret_cast<const std::byte*>(data.constData());
        const size_t consumed = process_->loadBytes(bytes, static_cast<size_t>(data.size()), &factory_);
        return consumed != 0 && consumed == static_cast<size_t>(data.size());
    }

}
