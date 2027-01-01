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
#include "core_tool_view_model.h"
#include "agile_vision/core/engine.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <QDataStream>
#include <QIODevice>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>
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

        int ClampInt(int value, int low, int high)
        {
            return value < low ? low : (value > high ? high : value);
        }
    }

    StudioDocument::StudioDocument()
    {
        buildBlankProject();
    }

    StudioDocument::~StudioDocument()
    {
        clear();
    }

    void StudioDocument::clear()
    {
        project_root_.clearChildren();
        flow_meta_.clear();
        scheme_meta_ = SchemeMeta{};
        current_flow_ = 0;
        flow_seed_ = 0;
        iid_seed_ = 0;
        resetUiScreen();
    }

    agv::core::Process* StudioDocument::appendFlow(const std::string& name)
    {
        std::string iid;
        ++flow_seed_;
        iid = "flow_" + std::to_string(flow_seed_);
        while(project_root_.findChild(iid, false) != nullptr){
            ++flow_seed_;
            iid = "flow_" + std::to_string(flow_seed_);
        }
        auto flow = std::make_shared<agv::core::Process>(iid);
        flow->setAlias(name);
        project_root_.appendChild(flow);
        flow_meta_[iid] = FlowMeta{};
        current_flow_ = flowCount() - 1;
        return flow.get();
    }

    void StudioDocument::buildBlankProject()
    {
        clear();
        SchemeMeta scheme;
        scheme.created = TodayText();
        scheme_meta_ = scheme;
        appendFlow("Untitled Scheme");
    }

    int StudioDocument::flowCount() const
    {
        return static_cast<int>(project_root_.sizeOfChildren());
    }

    agv::core::Process* StudioDocument::processAt(int index) const
    {
        if(index < 0){
            return nullptr;
        }
        const auto children = project_root_.child();
        if(static_cast<size_t>(index) >= children.size()){
            return nullptr;
        }
        return children[static_cast<size_t>(index)].get();
    }

    std::string StudioDocument::flowName(int index) const
    {
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return std::string();
        }
        const std::string& alias = flow->aliasCopy();
        if(alias.empty() || alias == "unnamed"){
            return "Process " + std::to_string(index + 1);
        }
        return alias;
    }

    int StudioDocument::flowNodeCount(int index) const
    {
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return 0;
        }
        return static_cast<int>(flow->sizeOfTools());
    }

    bool StudioDocument::setCurrentFlow(int index)
    {
        if(processAt(index) == nullptr){
            return false;
        }
        current_flow_ = index;
        return true;
    }

    int StudioDocument::createFlow(const std::string& name)
    {
        agv::core::Process* flow = appendFlow(name.empty() ? std::string("Untitled Process") : name);
        if(flow == nullptr){
            return -1;
        }
        return current_flow_;
    }

    bool StudioDocument::deleteFlow(int index)
    {
        if(flowCount() <= 1){
            return false;
        }
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return false;
        }
        const std::string iid = flow->iid();
        project_root_.removeChild(iid);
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
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return;
        }
        flow->setAlias(name);
    }

    int StudioDocument::flowEdgeCount(int index) const
    {
        agv::core::Process* flow = processAt(index);
        agv::core::Process* root = flow;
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

    // ---------- 用户界面编辑：运行画面控件模型（对应手册 2.4 示例布局） ----------
    QVariantMap StudioDocument::makeUiControl(const QString& id, const QString& type, int x, int y, int w, int h, int z,
        const QVariantMap& prop) const
    {
        QVariantMap control;
        control["id"] = id;
        control["type"] = type;
        control["x"] = x;
        control["y"] = y;
        control["w"] = w;
        control["h"] = h;
        control["z"] = z;
        control["prop"] = prop;
        return control;
    }

    QVariantMap StudioDocument::defaultUiProps(const QString& type) const
    {
        QVariantMap prop;
        if(type == QStringLiteral("image")){
            prop["source"] = QStringLiteral("Task1.采集图像");
            prop["encoding"] = QStringLiteral("灰度");
            prop["bg"] = QStringLiteral("#182A36");
            prop["graphic"] = QStringLiteral("#3EE6A8");
            prop["hLine"] = true;
            prop["vLine"] = true;
        }else if(type == QStringLiteral("image3d")){
            prop["surface"] = QStringLiteral("<NULL>");
            prop["rangeFrom"] = QStringLiteral("0.000");
            prop["rangeTo"] = QStringLiteral("65535.000");
            prop["axis"] = false;
        }else if(type == QStringLiteral("startButton")){
            prop["startText"] = QStringLiteral("运行");
            prop["stopText"] = QStringLiteral("停止");
            prop["font"] = QStringLiteral("Microsoft YaHei UI");
            prop["size"] = 22;
            prop["textColor"] = QStringLiteral("#FF2020");
            prop["defaultColor"] = QStringLiteral("#D9EFC0");
            prop["runColor"] = QStringLiteral("#F7D58B");
            prop["bevel"] = true;
        }else if(type == QStringLiteral("messageButton")){
            prop["text"] = QStringLiteral("触发检测");
            prop["tip"] = QString();
            prop["flow"] = QStringLiteral("Task1");
            prop["msgIndex"] = 0;
            prop["font"] = QStringLiteral("黑体");
            prop["size"] = 22;
            prop["textColor"] = QStringLiteral("#0000FF");
            prop["defaultColor"] = QStringLiteral("#E8D2B5");
            prop["bevel"] = true;
            prop["runtime"] = false;
            prop["hideOperator"] = false;
        }else if(type == QStringLiteral("toolButton")){
            prop["text"] = QStringLiteral("工具按钮");
            prop["flow"] = QStringLiteral("Task1");
            prop["tool"] = QStringLiteral("<NULL>");
            prop["font"] = QStringLiteral("黑体");
            prop["size"] = 22;
            prop["textColor"] = QStringLiteral("#0000FF");
            prop["defaultColor"] = QStringLiteral("#B7CCE0");
            prop["bevel"] = true;
            prop["runtime"] = false;
            prop["hideOperator"] = false;
        }else if(type == QStringLiteral("numberText")){
            prop["text"] = QStringLiteral("文本");
            prop["format"] = QStringLiteral("%f");
            prop["link"] = QString();
            prop["hAlign"] = QStringLiteral("left");
            prop["vAlign"] = QStringLiteral("center");
            prop["font"] = QStringLiteral("Microsoft YaHei UI");
            prop["size"] = 20;
            prop["color"] = QStringLiteral("#0000FF");
            prop["borderColor"] = QStringLiteral("#2B6BC9");
            prop["showBorder"] = false;
        }else if(type == QStringLiteral("statusText")){
            prop["okText"] = QStringLiteral("OK");
            prop["ngText"] = QStringLiteral("NG");
            prop["link"] = QString();
            prop["hAlign"] = QStringLiteral("center");
            prop["vAlign"] = QStringLiteral("center");
            prop["font"] = QStringLiteral("Microsoft YaHei UI");
            prop["size"] = 36;
            prop["okColor"] = QStringLiteral("#00E000");
            prop["ngColor"] = QStringLiteral("#FF2020");
        }else if(type == QStringLiteral("group")){
            prop["text"] = QStringLiteral("分组");
            prop["font"] = QStringLiteral("Microsoft YaHei UI");
            prop["size"] = 20;
            prop["color"] = QStringLiteral("#FF2020");
            prop["bg"] = QStringLiteral("#0D4C8B");
            prop["fillBg"] = false;
        }
        return prop;
    }

    int StudioDocument::nextUiZ() const
    {
        int max_z = 1;
        for(const QVariant& entry : ui_controls_){
            const QVariant z = entry.toMap().value("z");
            max_z = std::max(max_z, z.isValid() ? z.toInt() : 2);
        }
        return max_z + 1;
    }

    void StudioDocument::setUiScreenBg(const QString& color)
    {
        ui_screen_bg_ = color;
    }

    void StudioDocument::resetUiScreen()
    {
        ui_screen_bg_ = QStringLiteral("#F3F5F6");
        ui_controls_.clear();
        QVariantMap bar_prop = defaultUiProps(QStringLiteral("group"));
        bar_prop["text"] = QString();
        bar_prop["bar"] = true;
        ui_controls_.append(makeUiControl(QStringLiteral("BAR_TOP"), QStringLiteral("group"), 14, 14, 862, 10, 2, bar_prop));

        ui_controls_.append(makeUiControl(QStringLiteral("IMAGE_01"), QStringLiteral("image"), 28, 32, 520, 424, 3,
            defaultUiProps(QStringLiteral("image"))));

        QVariantMap status_prop = defaultUiProps(QStringLiteral("statusText"));
        status_prop["link"] = QStringLiteral("Task1.点到点-状态");
        status_prop["size"] = 56;
        status_prop["okColor"] = QStringLiteral("#00D000");
        ui_controls_.append(makeUiControl(QStringLiteral("STATUS_01"), QStringLiteral("statusText"), 580, 32, 180, 100, 4, status_prop));

        QVariantMap num_prop = defaultUiProps(QStringLiteral("numberText"));
        num_prop["text"] = QStringLiteral("内外圆心距：0.135");
        num_prop["format"] = QStringLiteral("内外圆心距：%f");
        num_prop["link"] = QStringLiteral("Task1.点到点-距离");
        num_prop["size"] = 22;
        num_prop["showBorder"] = true;
        ui_controls_.append(makeUiControl(QStringLiteral("NUM_01"), QStringLiteral("numberText"), 580, 144, 296, 56, 4, num_prop));

        QVariantMap group_prop = defaultUiProps(QStringLiteral("group"));
        group_prop["text"] = QStringLiteral("定位");
        group_prop["size"] = 30;
        group_prop["color"] = QStringLiteral("#FF2A2A");
        group_prop["bg"] = QStringLiteral("#D6E9F8");
        ui_controls_.append(makeUiControl(QStringLiteral("GROUP_01"), QStringLiteral("group"), 580, 212, 296, 56, 4, group_prop));

        ui_controls_.append(makeUiControl(QStringLiteral("BTN_RUN"), QStringLiteral("startButton"), 618, 290, 220, 56, 4,
            defaultUiProps(QStringLiteral("startButton"))));
        ui_controls_.append(makeUiControl(QStringLiteral("BAR_BOTTOM"), QStringLiteral("group"), 14, 512, 862, 10, 2, bar_prop));
    }

    QString StudioDocument::addUiControl(const QString& type, int x, int y, int w, int h)
    {
        int seed = ui_controls_.size() + 1;
        QString id;
        for(;;){
            id = QStringLiteral("CTRL_%1").arg(seed, 2, 10, QLatin1Char('0'));
            bool exists = false;
            for(const QVariant& entry : ui_controls_){
                if(entry.toMap().value("id").toString() == id){
                    exists = true;
                    break;
                }
            }
            if(!exists){
                break;
            }
            ++seed;
        }
        ui_controls_.append(makeUiControl(id, type, x, y, w, h, nextUiZ(), defaultUiProps(type)));
        return id;
    }

    void StudioDocument::updateUiControlProperty(const QString& id, const QString& key, const QVariant& value)
    {
        for(QVariant& entry : ui_controls_){
            QVariantMap control = entry.toMap();
            if(control.value("id").toString() != id){
                continue;
            }
            QVariantMap prop = control.value("prop").toMap();
            prop[key] = value;
            control["prop"] = prop;
            entry = control;
            return;
        }
    }

    void StudioDocument::updateUiControlGeometry(const QString& id, int x, int y, int w, int h)
    {
        for(QVariant& entry : ui_controls_){
            QVariantMap control = entry.toMap();
            if(control.value("id").toString() != id){
                continue;
            }
            control["x"] = x;
            control["y"] = y;
            control["w"] = w;
            control["h"] = h;
            entry = control;
            return;
        }
    }

    void StudioDocument::deleteUiControl(const QString& id)
    {
        for(int i = 0; i < ui_controls_.size(); ++i){
            if(ui_controls_.at(i).toMap().value("id").toString() == id){
                ui_controls_.removeAt(i);
                return;
            }
        }
    }

    void StudioDocument::bringUiControlToFront(const QString& id)
    {
        const int target_z = nextUiZ();
        for(QVariant& entry : ui_controls_){
            QVariantMap control = entry.toMap();
            if(control.value("id").toString() == id){
                control["z"] = target_z;
                entry = control;
                return;
            }
        }
    }

    void StudioDocument::sendUiControlToBack(const QString& id)
    {
        int min_z = 100;
        for(const QVariant& entry : ui_controls_){
            const QVariant z = entry.toMap().value("z");
            min_z = std::min(min_z, z.isValid() ? z.toInt() : 2);
        }
        for(QVariant& entry : ui_controls_){
            QVariantMap control = entry.toMap();
            if(control.value("id").toString() == id){
                control["z"] = min_z - 1;
                entry = control;
                return;
            }
        }
    }

    FlowMeta StudioDocument::flowMeta(int index) const
    {
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return FlowMeta{};
        }
        const auto it = flow_meta_.find(flow->iid());
        return it != flow_meta_.end() ? it->second : FlowMeta{};
    }

    void StudioDocument::setFlowMeta(int index, const FlowMeta& meta)
    {
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return;
        }
        flow_meta_[flow->iid()] = meta;
    }

    void StudioDocument::resetFlowMeta(int index)
    {
        agv::core::Process* flow = processAt(index);
        if(flow == nullptr){
            return;
        }
        flow_meta_[flow->iid()] = FlowMeta{};
    }

    void StudioDocument::ensureFlowMeta()
    {
        for(int i = 0; i < flowCount(); ++i){
            agv::core::Process* flow = processAt(i);
            if(flow != nullptr && flow_meta_.find(flow->iid()) == flow_meta_.end()){
                flow_meta_[flow->iid()] = FlowMeta{};
            }
        }
    }

    agv::core::Process* StudioDocument::currentProcess() const
    {
        return processAt(current_flow_);
    }

    agv::core::Process* StudioDocument::process() const
    {
        return currentProcess();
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
                if(tool->nameCopy() == buffer){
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
            if(pin.direction == agv::core::PinDirection::kIn){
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

    bool StudioDocument::runFrame()
    {
        agv::core::Process* current = process();
        if(current == nullptr){
            return false;
        }
        agv::core::ExecutionScope scope;
        scope.abort = std::make_shared<agv::core::AbortToken>();
        // 试运行由调用方自行 commit + wait：core 不再提供同步执行入口。
        const auto work_id = engine_.commit(current, agv::core::Engine::ResultCallback(), &scope);
        bool ok = false;
        if(work_id != agv::core::kNullId && engine_.wait(work_id, std::chrono::seconds(30)) == agv::core::Engine::WaitResult::kOk){
            agv::core::WorkResult result;
            ok = engine_.getResult(work_id, &result) && result.success;
        }
        return ok;
    }

    QByteArray StudioDocument::serialize() const
    {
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
            agv::core::Process* flow = processAt(i);
            if(flow == nullptr){
                continue;
            }
            const FlowMeta meta = flowMeta(i);
            QJsonObject flow_object;
            flow_object["iid"] = QString::fromStdString(flow->iid());
            flow_object["version"] = QString::fromStdString(meta.version);
            flow_object["mode"] = QString::fromStdString(meta.mode);
            flow_object["desc"] = QString::fromStdString(meta.desc);
            flow_object["retry"] = meta.retry;
            flow_object["timeout"] = meta.timeout;
            flows_array.append(flow_object);
        }
        QJsonObject ui_object;
        ui_object["bg"] = ui_screen_bg_;
        ui_object["controls"] = QJsonArray::fromVariantList(ui_controls_);
        QJsonObject root;
        root["scheme"] = scheme_object;
        root["flows"] = flows_array;
        root["uiScreen"] = ui_object;
        const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);

        const agv::ByteBuffer buffer = project_root_.serializeToBytes();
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
        if(data.isEmpty()){
            return false;
        }
        const QByteArray magic(kStudioFileMagic, kStudioFileMagicSize);
        QByteArray topology_bytes = data;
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
            topology_bytes = data.mid(kHeaderSize + static_cast<int>(json_size));
        }

        const auto* bytes = reinterpret_cast<const std::byte*>(topology_bytes.constData());
        project_root_.clearChildren();
        const size_t consumed = project_root_.loadBytes(bytes, static_cast<size_t>(topology_bytes.size()), &factory_);
        if(consumed == 0 || consumed != static_cast<size_t>(topology_bytes.size()) || flowCount() <= 0){
            return false;
        }

        resetSchemeMeta();
        resetUiScreen();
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
            const QJsonObject ui_object = root.value("uiScreen").toObject();
            if(ui_object.contains("bg")){
                ui_screen_bg_ = ui_object.value("bg").toString(ui_screen_bg_);
            }
            if(ui_object.contains("controls")){
                ui_controls_ = ui_object.value("controls").toArray().toVariantList();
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
        // 宿主在 ViewModel 边界把领域工具包装为 ToolViewModel；插件只接收 ViewModel，不接触 core。
        auto* view_model = new agv::toolbox::CoreToolViewModel(tool, nullptr, [this](){
            if(tool_name_changed_handler_){
                tool_name_changed_handler_();
            }
        });
        return toolbox_.createQuickPanel(clsid, view_model, parent);
    }

    QWidget* StudioDocument::createPluginPanel(const QString& clsid, agv::core::Tool* tool, QWidget* parent)
    {
        auto* view_model = new agv::toolbox::CoreToolViewModel(tool, nullptr, [this](){
            if(tool_name_changed_handler_){
                tool_name_changed_handler_();
            }
        });
        return toolbox_.createPanel(clsid, view_model, parent);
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
