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
#include <QDataStream>
#include <QIODevice>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cstddef>
#include <cstdio>

namespace agv::studio {

    namespace
    {
        constexpr int kMaxWorld = 8192;
        constexpr char kStudioFileMagic[] = "AGVSTUDIO3";
        constexpr int kStudioFileMagicSize = 10;

        std::string TodayText()
        {
            return QDate::currentDate().toString(Qt::ISODate).toStdString();
        }

        struct SeedNode
        {
            ToolKind kind;
            const char* iid;
            const char* name;
            int x;
            int y;
        };

        struct SeedLink
        {
            int from;
            const char* from_pin;
            int to;
            const char* to_pin;
        };

        const SeedNode kConnectorNodes[] = {
            {ToolKind::kCapture, "n1", "CAPTURE_01", 16, 112},
            {ToolKind::kLocate, "n2", "LOCATE_01", 190, 36},
            {ToolKind::kMeasure, "n3", "MEASURE_01", 190, 136},
            {ToolKind::kDefect, "n4", "DEFECT_01", 190, 236},
            {ToolKind::kLogic, "n5", "LOGIC_01", 380, 100},
            {ToolKind::kOutput, "n6", "OUTPUT_01", 578, 112},
        };
        const SeedLink kConnectorLinks[] = {
            {0, "out", 1, "img"},
            {0, "out", 2, "img"},
            {0, "out", 3, "img"},
            {1, "out", 4, "a"},
            {2, "out", 4, "b"},
            {3, "out", 4, "c"},
            {4, "out", 5, "trig"},
        };

        const SeedNode kAppearanceNodes[] = {
            {ToolKind::kCapture, "n1", "CAPTURE_01", 16, 112},
            {ToolKind::kLocate, "n2", "LOCATE_01", 190, 112},
            {ToolKind::kDefect, "n3", "DEFECT_01", 364, 112},
            {ToolKind::kOutput, "n4", "OUTPUT_01", 538, 112},
        };
        const SeedLink kAppearanceLinks[] = {
            {0, "out", 1, "img"},
            {0, "out", 2, "img"},
            {1, "out", 3, "trig"},
            {2, "out", 3, "data"},
        };

        const SeedNode kDimensionNodes[] = {
            {ToolKind::kCapture, "n1", "CAPTURE_01", 16, 112},
            {ToolKind::kLocate, "n2", "LOCATE_01", 190, 112},
            {ToolKind::kMeasure, "n3", "MEASURE_01", 364, 112},
            {ToolKind::kOutput, "n4", "OUTPUT_01", 538, 112},
        };
        const SeedLink kDimensionLinks[] = {
            {0, "out", 1, "img"},
            {0, "out", 2, "img"},
            {1, "out", 3, "trig"},
            {2, "out", 3, "data"},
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
                return agv::core::MakeTool<StudioTool>(kind, iid, &simulator_);
            });
            agv::core::ToolMetadata metadata;
            metadata.clsid = schema.clsid;
            metadata.name = schema.display_name;
            factory_.registerMetadata(schema.clsid, std::move(metadata));
        }
    }

    void StudioDocument::clear()
    {
        solution_.reset();
        flow_meta_.clear();
        scheme_meta_ = SchemeMeta{};
        current_flow_ = 0;
        flow_seed_ = 0;
        iid_seed_ = 0;
    }

    agv::core::Procedure* StudioDocument::appendFlow(const std::string& name)
    {
        if(solution_ == nullptr){
            return nullptr;
        }
        std::string iid;
        ++flow_seed_;
        iid = "flow_" + std::to_string(flow_seed_);
        while(solution_->findProcedure(iid) != nullptr){
            ++flow_seed_;
            iid = "flow_" + std::to_string(flow_seed_);
        }
        agv::core::Procedure* procedure = solution_->createProcedure(iid);
        if(procedure == nullptr){
            return nullptr;
        }
        procedure->setAlias(name);
        procedure->mutableRoot()->setAlias(name);
        flow_meta_[iid] = FlowMeta{};
        current_flow_ = flowCount() - 1;
        return procedure;
    }

    void StudioDocument::buildDefaultProject()
    {
        clear();
        solution_ = std::make_unique<agv::core::Solution>(2);
        SchemeMeta scheme;
        scheme.created = TodayText();
        scheme_meta_ = scheme;

        auto seed_flow = [this](const SeedNode* nodes, size_t count){
            for(size_t i = 0; i < count; ++i){
                const SeedNode& node = nodes[i];
                const ToolSchema* schema = FindSchema(node.kind);
                if(schema == nullptr){
                    continue;
                }
                auto tool = createTool(*schema, node.iid, node.x, node.y);
                if(tool != nullptr){
                    tool->setName(node.name);
                }
            }
        };
        auto link_flow = [this](const SeedLink* links, size_t count){
            for(size_t i = 0; i < count; ++i){
                connectByIndexPins(links[i].from, links[i].from_pin, links[i].to, links[i].to_pin);
            }
        };

        appendFlow("Connector Inspection · v1.2");
        seed_flow(kConnectorNodes, std::size(kConnectorNodes));
        link_flow(kConnectorLinks, std::size(kConnectorLinks));
        {
            FlowMeta meta = flowMeta(current_flow_);
            meta.version = "v1.2";
            setFlowMeta(current_flow_, meta);
        }

        appendFlow("Appearance Inspection · v1.0");
        seed_flow(kAppearanceNodes, std::size(kAppearanceNodes));
        link_flow(kAppearanceLinks, std::size(kAppearanceLinks));

        appendFlow("Dimension Recheck · v0.9");
        seed_flow(kDimensionNodes, std::size(kDimensionNodes));
        link_flow(kDimensionLinks, std::size(kDimensionLinks));
        {
            FlowMeta meta = flowMeta(current_flow_);
            meta.version = "v0.9";
            setFlowMeta(current_flow_, meta);
        }

        current_flow_ = 0;
    }

    void StudioDocument::buildBlankProject()
    {
        clear();
        solution_ = std::make_unique<agv::core::Solution>(2);
        SchemeMeta scheme;
        scheme.created = TodayText();
        scheme_meta_ = scheme;
        appendFlow("Untitled Scheme");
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

    int StudioDocument::flowCount() const
    {
        return solution_ != nullptr ? static_cast<int>(solution_->numberOfProcedures()) : 0;
    }

    agv::core::Procedure* StudioDocument::procedureAt(int index) const
    {
        if(solution_ == nullptr || index < 0){
            return nullptr;
        }
        int current = 0;
        for(auto it = solution_->begin(); it != solution_->end(); ++it, ++current){
            if(current == index){
                return it->get();
            }
        }
        return nullptr;
    }

    std::string StudioDocument::flowName(int index) const
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return std::string();
        }
        const std::string& alias = procedure->alias();
        if(alias.empty() || alias == "unnamed"){
            return "Process " + std::to_string(index + 1);
        }
        return alias;
    }

    int StudioDocument::flowNodeCount(int index) const
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr || procedure->root() == nullptr){
            return 0;
        }
        return static_cast<int>(procedure->root()->sizeOfTools());
    }

    bool StudioDocument::setCurrentFlow(int index)
    {
        if(procedureAt(index) == nullptr){
            return false;
        }
        current_flow_ = index;
        return true;
    }

    int StudioDocument::createFlow(const std::string& name)
    {
        if(solution_ == nullptr){
            return -1;
        }
        agv::core::Procedure* procedure = appendFlow(name.empty() ? std::string("Untitled Process") : name);
        if(procedure == nullptr){
            return -1;
        }
        const ToolSchema* capture = FindSchema(ToolKind::kCapture);
        if(capture != nullptr){
            addTool(*capture, 16, 112);
        }
        return current_flow_;
    }

    bool StudioDocument::deleteFlow(int index)
    {
        if(solution_ == nullptr || flowCount() <= 1){
            return false;
        }
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return false;
        }
        const std::string iid = procedure->iid();
        solution_->removeProcedure(iid);
        flow_meta_.erase(iid);
        if(current_flow_ >= flowCount()){
            current_flow_ = flowCount() - 1;
        }
        if(current_flow_ < 0){
            current_flow_ = 0;
        }
        return true;
    }

    void StudioDocument::setFlowName(int index, const std::string& name)
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return;
        }
        procedure->setAlias(name);
        procedure->mutableRoot()->setAlias(name);
    }

    int StudioDocument::flowEdgeCount(int index) const
    {
        agv::core::Procedure* procedure = procedureAt(index);
        agv::core::Process* root = procedure != nullptr ? procedure->mutableRoot() : nullptr;
        if(root == nullptr){
            return 0;
        }
        int count = 0;
        for(auto it = root->begin(); it != root->end(); ++it){
            count += static_cast<int>(it->get()->collectSinkLinkages().size());
        }
        return count;
    }

    int StudioDocument::totalToolCount() const
    {
        int total = 0;
        for(int i = 0; i < flowCount(); ++i){
            total += flowNodeCount(i);
        }
        return total;
    }

    void StudioDocument::setSchemeMeta(const SchemeMeta& meta)
    {
        scheme_meta_ = meta;
    }

    void StudioDocument::resetSchemeMeta()
    {
        scheme_meta_ = SchemeMeta{};
        scheme_meta_.created = TodayText();
    }

    FlowMeta StudioDocument::flowMeta(int index) const
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return FlowMeta{};
        }
        const auto it = flow_meta_.find(procedure->iid());
        return it != flow_meta_.end() ? it->second : FlowMeta{};
    }

    void StudioDocument::setFlowMeta(int index, const FlowMeta& meta)
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return;
        }
        flow_meta_[procedure->iid()] = meta;
    }

    void StudioDocument::resetFlowMeta(int index)
    {
        agv::core::Procedure* procedure = procedureAt(index);
        if(procedure == nullptr){
            return;
        }
        flow_meta_[procedure->iid()] = FlowMeta{};
    }

    void StudioDocument::ensureFlowMeta()
    {
        for(int i = 0; i < flowCount(); ++i){
            agv::core::Procedure* procedure = procedureAt(i);
            if(procedure != nullptr && flow_meta_.find(procedure->iid()) == flow_meta_.end()){
                flow_meta_[procedure->iid()] = FlowMeta{};
            }
        }
    }

    agv::core::Procedure* StudioDocument::currentProcedure() const
    {
        return procedureAt(current_flow_);
    }

    agv::core::Process* StudioDocument::process() const
    {
        agv::core::Procedure* procedure = currentProcedure();
        return procedure != nullptr ? procedure->mutableRoot() : nullptr;
    }

    std::vector<agv::core::Tool*> StudioDocument::tools() const
    {
        std::vector<agv::core::Tool*> list;
        agv::core::Process* current = process();
        if(current == nullptr){
            return list;
        }
        for(auto it = current->begin(); it != current->end(); ++it){
            list.push_back(it->get());
        }
        return list;
    }

    agv::core::Tool* StudioDocument::findTool(const std::string& iid) const
    {
        agv::core::Process* current = process();
        if(current == nullptr){
            return nullptr;
        }
        for(auto it = current->begin(); it != current->end(); ++it){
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

    agv::core::Tool* StudioDocument::createTool(const ToolSchema& schema, const std::string& iid, int x, int y)
    {
        agv::core::Process* current = process();
        if(current == nullptr){
            return nullptr;
        }
        auto tool = std::make_unique<StudioTool>(schema.kind, iid, &simulator_);
        tool->setPropertyInt("ui.x", ClampInt(x, 0, kMaxWorld));
        tool->setPropertyInt("ui.y", ClampInt(y, 0, kMaxWorld));
        tool->setPropertyString("ui.title", agv::String());
        tool->setName(uniqueName(schema.sub_prefix));
        auto* raw = tool.get();
        current->appendTool(std::move(tool));
        return raw;
    }

    agv::core::Tool* StudioDocument::addTool(const ToolSchema& schema, int x, int y)
    {
        if(process() == nullptr){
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
        agv::core::Process* current = process();
        agv::core::Tool* tool = findTool(iid);
        if(current == nullptr || tool == nullptr){
            return;
        }
        current->removeTool(tool);
    }

    bool StudioDocument::connectTools(const std::string& from_id, const std::string& to_id)
    {
        agv::core::Tool* source_tool = findTool(from_id);
        agv::core::Tool* sink_tool = findTool(to_id);
        if(source_tool == nullptr || sink_tool == nullptr || source_tool == sink_tool){
            return false;
        }
        std::string source_key;
        for(const auto& pin : source_tool->pinMetadata()){
            if(pin.direction == agv::core::PinDirection::kOut && pin.key != agv::core::Tool::kStatusPinKey){
                source_key = pin.key;
                break;
            }
        }
        std::string sink_key;
        for(const auto& pin : sink_tool->pinMetadata()){
            if(pin.direction == agv::core::PinDirection::kIn && !pin.deprecated){
                sink_key = pin.key;
                break;
            }
        }
        if(source_key.empty() || sink_key.empty()){
            return false;
        }
        return connectPins(from_id, source_key, to_id, sink_key);
    }

    bool StudioDocument::connectPins(const std::string& from_id, const std::string& from_pin,
        const std::string& to_id, const std::string& to_pin)
    {
        agv::core::Tool* source_tool = findTool(from_id);
        agv::core::Tool* sink_tool = findTool(to_id);
        if(source_tool == nullptr || sink_tool == nullptr || source_tool == sink_tool){
            return false;
        }
        // 引脚访问走 const 重载：非 const 重载是 protected，只供 Tool 子类使用。
        const auto* const_source = static_cast<const agv::core::Tool*>(source_tool);
        const agv::core::SourcePin* output = const_source->getSourcePin(from_pin);
        if(output == nullptr){
            return false;
        }
        const auto* const_sink = static_cast<const agv::core::Tool*>(sink_tool);
        const agv::core::SinkPin* sink = const_sink->getSinkPin(to_pin);
        if(sink == nullptr){
            return false;
        }
        // 框架公开的 connect 需要可变源引脚；源工具生命周期由 Process 保证，与 TopologyCodec 同法。
        return sink_tool->connect(to_pin, const_cast<agv::core::SourcePin*>(output));
    }

    void StudioDocument::disconnectPins(const std::string& to_id, const std::string& to_pin)
    {
        agv::core::Tool* sink_tool = findTool(to_id);
        if(sink_tool != nullptr){
            sink_tool->connect(to_pin, nullptr);
        }
    }

    void StudioDocument::disconnectTools(const std::string& from_id, const std::string& to_id)
    {
        agv::core::Tool* source_tool = findTool(from_id);
        agv::core::Tool* sink_tool = findTool(to_id);
        if(source_tool == nullptr || sink_tool == nullptr){
            return;
        }
        for(const auto& link : sink_tool->collectSinkLinkages()){
            if(link.source == source_tool){
                sink_tool->connect(link.sink_key, nullptr);
            }
        }
    }

    void StudioDocument::connectByIndexPins(int from_index, const std::string& from_pin, int to_index, const std::string& to_pin)
    {
        const auto list = tools();
        if(from_index < 0 || to_index < 0 || from_index >= static_cast<int>(list.size()) || to_index >= static_cast<int>(list.size())){
            return;
        }
        connectPins(list[from_index]->iid(), from_pin, list[to_index]->iid(), to_pin);
    }

    bool StudioDocument::runFrame()
    {
        agv::core::Process* current = process();
        if(current == nullptr){
            return false;
        }
        simulator_.beginFrame();
        agv::core::ExecutionScope scope;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        const bool ok = current->run(scope);
        simulator_.finishFrame();
        return ok;
    }

    FrameResult StudioDocument::lastFrame() const
    {
        return simulator_.result();
    }

    QByteArray StudioDocument::serialize() const
    {
        if(solution_ == nullptr){
            return QByteArray();
        }
        QJsonObject scheme_object;
        scheme_object["name"] = QString::fromStdString(scheme_meta_.name);
        scheme_object["version"] = QString::fromStdString(scheme_meta_.version);
        scheme_object["desc"] = QString::fromStdString(scheme_meta_.desc);
        scheme_object["created"] = QString::fromStdString(scheme_meta_.created);
        scheme_object["pcIp"] = QString::fromStdString(scheme_meta_.pc_ip);
        scheme_object["plcIp"] = QString::fromStdString(scheme_meta_.plc_ip);
        scheme_object["port"] = scheme_meta_.port;
        scheme_object["slaveId"] = scheme_meta_.slave_id;
        scheme_object["cycle"] = scheme_meta_.cycle;
        scheme_object["autoSave"] = scheme_meta_.auto_save;

        QJsonArray flows_array;
        for(int i = 0; i < flowCount(); ++i){
            agv::core::Procedure* procedure = procedureAt(i);
            if(procedure == nullptr){
                continue;
            }
            const FlowMeta meta = flowMeta(i);
            QJsonObject flow_object;
            flow_object["iid"] = QString::fromStdString(procedure->iid());
            flow_object["version"] = QString::fromStdString(meta.version);
            flow_object["mode"] = QString::fromStdString(meta.mode);
            flow_object["desc"] = QString::fromStdString(meta.desc);
            flow_object["retry"] = meta.retry;
            flow_object["timeout"] = meta.timeout;
            flows_array.append(flow_object);
        }
        QJsonObject root;
        root["scheme"] = scheme_object;
        root["flows"] = flows_array;
        const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);

        const agv::ByteBuffer buffer = solution_->serializeToBytes();
        QByteArray output;
        QDataStream stream(&output, QIODevice::WriteOnly);
        stream.setVersion(QDataStream::Qt_6_5);
        stream.writeRawData(kStudioFileMagic, kStudioFileMagicSize);
        stream << static_cast<quint32>(json.size());
        output.append(json);
        output.append(reinterpret_cast<const char*>(buffer.data()), static_cast<int>(buffer.size()));
        return output;
    }

    bool StudioDocument::load(const QByteArray& data)
    {
        if(solution_ == nullptr || data.isEmpty()){
            return false;
        }
        const QByteArray magic(kStudioFileMagic, kStudioFileMagicSize);
        QByteArray solution_bytes = data;
        QByteArray json;
        if(data.startsWith(magic)){
            constexpr int kHeaderSize = kStudioFileMagicSize + 4;
            if(data.size() < kHeaderSize){
                return false;
            }
            QDataStream stream(data);
            stream.setVersion(QDataStream::Qt_6_5);
            char header[kStudioFileMagicSize] = {0};
            if(stream.readRawData(header, kStudioFileMagicSize) != kStudioFileMagicSize){
                return false;
            }
            quint32 json_size = 0;
            stream >> json_size;
            if(json_size > static_cast<quint32>(data.size() - kHeaderSize)){
                return false;
            }
            json = data.mid(kHeaderSize, static_cast<int>(json_size));
            solution_bytes = data.mid(kHeaderSize + static_cast<int>(json_size));
        }

        const auto* bytes = reinterpret_cast<const std::byte*>(solution_bytes.constData());
        const size_t consumed = solution_->loadBytes(bytes, static_cast<size_t>(solution_bytes.size()), &factory_);
        if(consumed == 0 || consumed != static_cast<size_t>(solution_bytes.size()) || flowCount() <= 0){
            return false;
        }

        resetSchemeMeta();
        flow_meta_.clear();
        if(!json.isEmpty()){
            const QJsonObject root = QJsonDocument::fromJson(json).object();
            const QJsonObject scheme_object = root.value("scheme").toObject();
            const SchemeMeta defaults = scheme_meta_;
            SchemeMeta scheme;
            scheme.name = scheme_object.value("name").toString(QString::fromStdString(defaults.name)).toStdString();
            scheme.version = scheme_object.value("version").toString(QString::fromStdString(defaults.version)).toStdString();
            scheme.desc = scheme_object.value("desc").toString(QString::fromStdString(defaults.desc)).toStdString();
            scheme.created = scheme_object.value("created").toString(QString::fromStdString(defaults.created)).toStdString();
            scheme.pc_ip = scheme_object.value("pcIp").toString(QString::fromStdString(defaults.pc_ip)).toStdString();
            scheme.plc_ip = scheme_object.value("plcIp").toString(QString::fromStdString(defaults.plc_ip)).toStdString();
            scheme.port = scheme_object.value("port").toInt(defaults.port);
            scheme.slave_id = scheme_object.value("slaveId").toInt(defaults.slave_id);
            scheme.cycle = scheme_object.value("cycle").toInt(defaults.cycle);
            scheme.auto_save = scheme_object.value("autoSave").toBool(defaults.auto_save);
            scheme_meta_ = scheme;

            const QJsonArray flows_array = root.value("flows").toArray();
            for(const auto& value : flows_array){
                const QJsonObject flow_object = value.toObject();
                const std::string iid = flow_object.value("iid").toString().toStdString();
                if(iid.empty()){
                    continue;
                }
                FlowMeta meta;
                meta.version = flow_object.value("version").toString("v1.0").toStdString();
                meta.mode = flow_object.value("mode").toString("Continuous Run").toStdString();
                meta.desc = flow_object.value("desc").toString().toStdString();
                meta.retry = flow_object.value("retry").toInt(2);
                meta.timeout = flow_object.value("timeout").toBool(true);
                flow_meta_[iid] = meta;
            }
        }
        ensureFlowMeta();
        current_flow_ = 0;
        return true;
    }

    void StudioDocument::loadToolboxPlugins(const QString& dir)
    {
        toolbox_.load(dir, &factory_);
    }

    QVariantList StudioDocument::pluginToolsVariant() const
    {
        return toolbox_.toVariantList();
    }

    const AgvToolPluginInfo* StudioDocument::findPluginByType(const std::string& type_key) const
    {
        return toolbox_.find(QString::fromStdString(type_key));
    }

    const AgvToolPluginInfo* StudioDocument::findPluginByClsid(const std::string& clsid) const
    {
        return toolbox_.get(QString::fromStdString(clsid));
    }

    bool StudioDocument::pluginHasQmlPanel(const QString& clsid) const
    {
        return toolbox_.hasQmlPanel(clsid);
    }

    void StudioDocument::setLanguage(const QString& locale)
    {
        toolbox_.setLanguage(locale);
    }

    QQuickItem* StudioDocument::createPluginQuickPanel(const QString& clsid, agv::core::Tool* tool, QQuickItem* parent)
    {
        return toolbox_.createQuickPanel(clsid, tool, parent);
    }

    QWidget* StudioDocument::createPluginPanel(const QString& clsid, agv::core::Tool* tool, QWidget* parent)
    {
        return toolbox_.createPanel(clsid, tool, parent);
    }

    agv::core::Tool* StudioDocument::addPluginTool(const std::string& clsid, const std::string& prefix, const std::string& title, int x, int y)
    {
        agv::core::Process* current = process();
        if(current == nullptr){
            return nullptr;
        }
        std::string iid;
        ++iid_seed_;
        iid = "p" + std::to_string(iid_seed_);
        while(findTool(iid) != nullptr){
            ++iid_seed_;
            iid = "p" + std::to_string(iid_seed_);
        }
        agv::core::ToolUPtr tool = factory_.createTool(clsid, iid);
        if(tool == nullptr){
            return nullptr;
        }
        if(tool->hasProperty("ui.x")){
            tool->setPropertyInt("ui.x", ClampInt(x, 0, kMaxWorld));
        }
        if(tool->hasProperty("ui.y")){
            tool->setPropertyInt("ui.y", ClampInt(y, 0, kMaxWorld));
        }
        if(tool->hasProperty("ui.title") && !title.empty()){
            tool->setPropertyString("ui.title", agv::String(title));
        }
        tool->setName(uniqueName(prefix.empty() ? std::string("TOOL") : prefix));
        agv::core::Tool* raw = tool.get();
        current->appendTool(std::move(tool));
        return raw;
    }

}
