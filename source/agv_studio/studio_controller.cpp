/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_controller.cpp  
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

#include "studio_controller.h"
#include "studio_tool.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <algorithm>

using agv::core::SinkPin;
using agv::core::SourcePin;
using agv::core::Tool;

namespace agv::studio {

    namespace
    {
        constexpr int kCanvasWidth = 760;
        constexpr int kCanvasHeight = 340;
        constexpr int kNodeWidth = 104;
        constexpr int kNodeHeight = 58;

        QVariantList ToStringList(const std::vector<std::string>& values)
        {
            QVariantList list;
            for(const auto& value : values){
                list.append(QString::fromStdString(value));
            }
            return list;
        }
    }

    StudioController::StudioController(QObject* parent)
        : QObject(parent)
    {
        selected_id_ = QStringLiteral("n2");
        tick_timer_.setInterval(900);
        connect(&tick_timer_, &QTimer::timeout, this, &StudioController::advanceFrame);
        resetRunStats();

        QVariantList seeds;
        struct Seed
        {
            int frame;
            bool ok;
            const char* score;
            const char* defects;
            const char* elapsed;
        };
        const Seed kSeeds[] = {
            {1284, false, "0.97", "1", "23.4 ms"},
            {1283, true, "0.96", "0", "22.8 ms"},
            {1282, true, "0.98", "0", "23.1 ms"},
            {1281, true, "0.95", "0", "22.6 ms"},
            {1280, true, "0.97", "0", "23.0 ms"},
            {1279, true, "0.96", "0", "22.9 ms"},
            {1278, true, "0.98", "0", "23.3 ms"},
        };
        for(const auto& seed : kSeeds){
            QVariantMap row;
            row["frame"] = seed.frame;
            row["ok"] = seed.ok;
            row["score"] = QString::fromLatin1(seed.score);
            row["defects"] = QString::fromLatin1(seed.defects);
            row["time"] = QString::fromLatin1(seed.elapsed);
            row["fresh"] = false;
            history_.append(row);
        }
    }

    StudioController::~StudioController()
    {
        tick_timer_.stop();
    }

    Tool* StudioController::selectedToolPtr() const
    {
        if(selected_id_.isEmpty()){
            return nullptr;
        }
        return document_.findTool(selected_id_.toStdString());
    }

    StudioTool* StudioController::selectedStudioTool() const
    {
        return dynamic_cast<StudioTool*>(selectedToolPtr());
    }

    const ToolSchema* StudioController::selectedSchema() const
    {
        StudioTool* tool = selectedStudioTool();
        return tool != nullptr ? FindSchema(tool->kind()) : nullptr;
    }

    QString StudioController::displayNameOf(const Tool& tool, const ToolSchema& schema) const
    {
        const auto title = tool.propertyString("ui.title");
        if(title.has_value() && !title->empty()){
            return QString::fromStdString(*title);
        }
        return QString::fromStdString(schema.display_name);
    }

    QVariantList StudioController::nodes() const
    {
        QVariantList list;
        for(const auto* tool : document_.tools()){
            const auto* studio_tool = dynamic_cast<const StudioTool*>(tool);
            if(studio_tool == nullptr){
                continue;
            }
            const ToolSchema* schema = FindSchema(studio_tool->kind());
            if(schema == nullptr){
                continue;
            }
            QVariantMap node;
            node["id"] = QString::fromStdString(tool->iid());
            node["type"] = QString::fromStdString(schema->type_key);
            node["name"] = displayNameOf(*tool, *schema);
            node["sub"] = QString::fromStdString(tool->name());
            node["x"] = tool->propertyInt("ui.x").value_or(0);
            node["y"] = tool->propertyInt("ui.y").value_or(0);
            node["selected"] = QString::fromStdString(tool->iid()) == selected_id_;
            node["error"] = schema->kind == ToolKind::kDefect;
            list.append(node);
        }
        return list;
    }

    QVariantList StudioController::edges() const
    {
        QVariantList list;
        for(auto* tool : document_.tools()){
            // 同 document：非 const 的 getSinkPin 是 protected，这里走 const 重载。
            const auto* const_tool = static_cast<const Tool*>(tool);
            for(const char* key : {"In", "In2"}){
                const SinkPin* sink = const_tool->getSinkPin(key);
                if(sink == nullptr || sink->source() == nullptr){
                    continue;
                }
                const SourcePin* source = sink->source();
                const Tool* owner = source->desc().owner;
                if(owner == nullptr){
                    continue;
                }
                QVariantMap edge;
                edge["from"] = QString::fromStdString(owner->iid());
                edge["to"] = QString::fromStdString(tool->iid());
                const auto* owner_studio = dynamic_cast<const StudioTool*>(owner);
                edge["hot"] = owner_studio != nullptr && owner_studio->kind() == ToolKind::kDefect;
                list.append(edge);
            }
        }
        return list;
    }

    QVariantList StudioController::paramFields() const
    {
        QVariantList list;
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            return list;
        }
        for(const auto& field : schema->fields){
            if(field.tab != param_tab_){
                continue;
            }
            QVariantMap item;
            item["key"] = QString::fromStdString(field.key);
            item["label"] = QString::fromStdString(field.label);
            item["editor"] = static_cast<int>(field.editor);
            item["type"] = static_cast<int>(field.type);
            item["min"] = field.min_value;
            item["max"] = field.max_value;
            item["step"] = field.step;
            item["decimals"] = field.decimals;
            item["unit"] = QString::fromStdString(field.unit);
            item["options"] = ToStringList(field.options);
            switch(field.editor){
                case EditorKind::kRange:
                    if(field.type == agv::core::DataType::kInt){
                        item["value"] = tool->propertyInt(field.key).value_or(field.default_int);
                    }else{
                        item["value"] = tool->propertyFloat(field.key).value_or(static_cast<float>(field.default_float));
                    }
                    break;
                case EditorKind::kSwitch:
                    item["value"] = tool->propertyBool(field.key).value_or(field.default_bool);
                    break;
                case EditorKind::kXywh:
                {
                    const agv::String base = field.key;
                    QVariantMap roi;
                    roi["x"] = tool->propertyInt(base + ".x").value_or(field.xywh[0]);
                    roi["y"] = tool->propertyInt(base + ".y").value_or(field.xywh[1]);
                    roi["w"] = tool->propertyInt(base + ".w").value_or(field.xywh[2]);
                    roi["h"] = tool->propertyInt(base + ".h").value_or(field.xywh[3]);
                    item["value"] = roi;
                    item["valueX"] = roi["x"];
                    item["valueY"] = roi["y"];
                    item["valueW"] = roi["w"];
                    item["valueH"] = roi["h"];
                    break;
                }
                case EditorKind::kSelect:
                case EditorKind::kText:
                case EditorKind::kTemplate:
                default:
                {
                    const auto value = tool->propertyString(field.key);
                    item["value"] = value.has_value() ? QString::fromStdString(*value) : QString::fromStdString(field.default_string);
                    break;
                }
            }
            list.append(item);
        }
        return list;
    }

    QVariantMap StudioController::selectedTool() const
    {
        QVariantMap map;
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            map["valid"] = false;
            return map;
        }
        map["valid"] = true;
        map["id"] = QString::fromStdString(tool->iid());
        map["type"] = QString::fromStdString(schema->type_key);
        map["name"] = displayNameOf(*tool, *schema);
        map["sub"] = QString::fromStdString(tool->name());
        return map;
    }

    QVariantMap StudioController::nodeById(const QString& id) const
    {
        const auto list = nodes();
        for(const auto& entry : list){
            const QVariantMap node = entry.toMap();
            if(node.value("id").toString() == id){
                return node;
            }
        }
        return QVariantMap();
    }

    QVariantMap StudioController::frame() const
    {
        QVariantMap map;
        map["frame"] = frame_no_;
        map["ok"] = last_ok_;
        map["score"] = QString::number(last_score_, 'f', 2);
        map["pos"] = QStringLiteral("%1, %2").arg(last_x_).arg(last_y_);
        map["defects"] = QString::number(last_defects_);
        map["time"] = QString::number(last_elapsed_ms_, 'f', 1) + QStringLiteral(" ms");
        map["valid"] = frame_valid_;
        if(frame_no_ > 0){
            map["subtitle"] = QStringLiteral("第 %1 帧 · 已判定").arg(frame_no_);
        }else{
            map["subtitle"] = QStringLiteral("等待触发 · 尚无帧");
        }
        return map;
    }

    QVariantMap StudioController::stats() const
    {
        QVariantMap map;
        map["frame"] = frame_no_;
        map["ok"] = count_ok_;
        map["ng"] = count_ng_;
        map["total"] = count_ok_ + count_ng_;
        map["fps"] = 42;
        return map;
    }

    void StudioController::notify(const QString& text)
    {
        emit toastRequested(text);
    }

    void StudioController::selectNode(const QString& id)
    {
        if(id == selected_id_){
            if(param_tab_ != 0){
                param_tab_ = 0;
                emit tabChanged();
                emit paramsChanged();
            }
            return;
        }
        if(document_.findTool(id.toStdString()) == nullptr){
            return;
        }
        selected_id_ = id;
        param_tab_ = 0;
        emit tabChanged();
        emit selectedChanged();
        emit paramsChanged();
        emit nodesChanged();
    }

    void StudioController::moveNode(const QString& id, int x, int y)
    {
        agv::core::Tool* tool = document_.findTool(id.toStdString());
        if(tool == nullptr){
            return;
        }
        const int clamped_x = std::clamp(x, 0, kCanvasWidth - kNodeWidth);
        const int clamped_y = std::clamp(y, 0, kCanvasHeight - kNodeHeight);
        if(tool->propertyInt("ui.x").value_or(0) == clamped_x && tool->propertyInt("ui.y").value_or(0) == clamped_y){
            return;
        }
        tool->setPropertyInt("ui.x", clamped_x);
        tool->setPropertyInt("ui.y", clamped_y);
        markDirty();
    }

    void StudioController::addTool(const QString& type, const QString& title, const QString& prefix, int x, int y)
    {
        const ToolSchema* schema = FindSchemaByType(type.toStdString());
        if(schema == nullptr){
            return;
        }
        auto tool = document_.addTool(*schema, x, y);
        if(tool == nullptr){
            return;
        }
        if(!title.isEmpty() && title.toStdString() != schema->display_name){
            tool->setPropertyString("ui.title", title.toStdString());
        }
        if(!prefix.isEmpty()){
            tool->setName(document_.uniqueName(prefix.toStdString()));
        }
        selected_id_ = QString::fromStdString(tool->iid());
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(QStringLiteral("已添加 %1，节点未连接").arg(title.isEmpty() ? QString::fromStdString(schema->display_name) : title));
    }

    void StudioController::deleteSelected()
    {
        if(document_.tools().size() <= 1){
            emit toastRequested(QStringLiteral("至少保留一个工具"));
            return;
        }
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            return;
        }
        const QString removed = displayNameOf(*tool, *schema);
        document_.removeTool(selected_id_.toStdString());
        const auto remaining = document_.tools();
        selected_id_ = remaining.empty() ? QString() : QString::fromStdString(remaining.front()->iid());
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(QStringLiteral("已删除 %1").arg(removed));
    }

    void StudioController::autoLayout()
    {
        const auto tools = document_.tools();
        for(size_t i = 0; i < tools.size(); ++i){
            const int column = static_cast<int>(i) % 3;
            const int row = static_cast<int>(i) / 3;
            tools[i]->setPropertyInt("ui.x", 16 + column * 148);
            tools[i]->setPropertyInt("ui.y", 16 + row * 90);
        }
        markDirty();
        emit nodesChanged();
        emit toastRequested(QStringLiteral("已自动排列节点"));
    }

    void StudioController::setParamTab(int tab)
    {
        const int clamped = std::clamp(tab, 0, 2);
        if(clamped == param_tab_){
            return;
        }
        param_tab_ = clamped;
        emit tabChanged();
        emit paramsChanged();
    }

    void StudioController::setParamValue(const QString& key, const QVariant& value)
    {
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            return;
        }
        const std::string field_key = key.toStdString();
        for(const auto& field : schema->fields){
            const bool exact = field_key == field.key;
            const bool child = field_key.rfind(field.key + ".", 0) == 0;
            if(!exact && !child){
                continue;
            }
            switch(field.editor){
                case EditorKind::kRange:
                    if(field.type == agv::core::DataType::kInt){
                        tool->setPropertyInt(field.key, value.toInt());
                    }else{
                        tool->setPropertyFloat(field.key, value.toFloat());
                    }
                    break;
                case EditorKind::kSwitch:
                    tool->setPropertyBool(field.key, value.toBool());
                    break;
                case EditorKind::kXywh:
                    if(child){
                        tool->setPropertyInt(field_key, value.toInt());
                    }
                    break;
                case EditorKind::kSelect:
                case EditorKind::kText:
                case EditorKind::kTemplate:
                default:
                    tool->setPropertyString(field.key, value.toString().toStdString());
                    break;
            }
            markDirty();
            return;
        }
    }

    void StudioController::resetParams()
    {
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            return;
        }
        for(const auto& field : schema->fields){
            if(field.editor == EditorKind::kXywh){
                tool->resetProperty(field.key + ".x");
                tool->resetProperty(field.key + ".y");
                tool->resetProperty(field.key + ".w");
                tool->resetProperty(field.key + ".h");
            }else{
                tool->resetProperty(field.key);
            }
        }
        markDirty();
        emit paramsChanged();
        emit toastRequested(QStringLiteral("参数已重置"));
    }

    void StudioController::applyParams()
    {
        agv::core::Tool* tool = selectedToolPtr();
        const ToolSchema* schema = selectedSchema();
        if(tool == nullptr || schema == nullptr){
            return;
        }
        markDirty();
        emit toastRequested(QStringLiteral("参数已应用到 %1").arg(displayNameOf(*tool, *schema)));
    }

    void StudioController::toggleRun()
    {
        if(running_){
            running_ = false;
            tick_timer_.stop();
            run_state_ = QStringLiteral("已暂停");
            emit runningChanged();
            emit runStateChanged();
            emit statsChanged();
            emit toastRequested(QStringLiteral("已暂停"));
            return;
        }
        running_ = true;
        run_state_ = QStringLiteral("运行中");
        tick_timer_.start();
        emit runningChanged();
        emit runStateChanged();
        emit statsChanged();
        emit toastRequested(QStringLiteral("已开始连续运行"));
    }

    void StudioController::stopRun()
    {
        const bool was_running = running_;
        running_ = false;
        tick_timer_.stop();
        run_state_ = QStringLiteral("已停止");
        emit runningChanged();
        emit runStateChanged();
        emit statsChanged();
        if(was_running){
            emit toastRequested(QStringLiteral("已停止"));
        }else{
            emit toastRequested(QStringLiteral("流程已停止"));
        }
    }

    void StudioController::advanceFrame()
    {
        if(!document_.runFrame()){
            tick_timer_.stop();
            running_ = false;
            run_state_ = QStringLiteral("已停止");
            emit runningChanged();
            emit runStateChanged();
            emit statsChanged();
            emit toastRequested(QStringLiteral("流程执行失败，请检查连线"));
            return;
        }
        const FrameResult result = document_.lastFrame();
        frame_no_ = result.frame;
        last_ok_ = result.ok;
        last_score_ = result.score;
        last_x_ = result.x;
        last_y_ = result.y;
        last_defects_ = result.defects;
        last_elapsed_ms_ = result.elapsed_ms;
        frame_valid_ = true;
        if(result.ok){
            ++count_ok_;
        }else{
            ++count_ng_;
        }
        pushHistoryRow(result, true);
        emit frameChanged();
        emit statsChanged();
    }

    void StudioController::pushHistoryRow(const FrameResult& result, bool fresh)
    {
        QVariantMap row;
        row["frame"] = result.frame;
        row["ok"] = result.ok;
        row["score"] = QString::number(result.score, 'f', 2);
        row["defects"] = QString::number(result.defects);
        row["time"] = QString::number(result.elapsed_ms, 'f', 1) + QStringLiteral(" ms");
        row["fresh"] = fresh;
        history_.prepend(row);
        while(history_.size() > 7){
            history_.removeLast();
        }
        emit historyChanged();
    }

    void StudioController::newProject()
    {
        tick_timer_.stop();
        running_ = false;
        document_.buildBlankProject();
        const auto tools = document_.tools();
        selected_id_ = tools.empty() ? QString() : QString::fromStdString(tools.front()->iid());
        param_tab_ = 0;
        project_name_ = QStringLiteral("未命名方案");
        project_path_.clear();
        frame_no_ = 0;
        count_ok_ = 0;
        count_ng_ = 0;
        last_ok_ = true;
        last_score_ = 0.0;
        last_defects_ = 0;
        last_elapsed_ms_ = 0.0;
        frame_valid_ = false;
        history_.clear();
        run_state_ = QStringLiteral("就绪");
        dirty_ = true;
        emitDocumentChanged();
        emit tabChanged();
        emit historyChanged();
        emit frameChanged();
        emit statsChanged();
        emit runningChanged();
        emit runStateChanged();
        emit dirtyChanged();
        emit projectChanged();
        emit toastRequested(QStringLiteral("已新建工程：未命名方案"));
    }

    namespace
    {
        // FileDialog 给出的是 file: URL，QFile 需要本地路径。
        QString ToLocalPath(const QString& path)
        {
            if(path.startsWith("file:", Qt::CaseInsensitive)){
                return QUrl(path).toLocalFile();
            }
            return path;
        }
    }

    bool StudioController::saveProject(const QString& raw_path)
    {
        const QString path = ToLocalPath(raw_path);
        if(path.isEmpty()){
            return false;
        }
        const QByteArray data = document_.serialize();
        if(data.isEmpty()){
            emit toastRequested(QStringLiteral("保存失败：当前流程为空"));
            return false;
        }
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            emit toastRequested(QStringLiteral("保存失败：无法写入 %1").arg(path));
            return false;
        }
        const qint64 written = file.write(data);
        file.close();
        if(written != data.size()){
            emit toastRequested(QStringLiteral("保存失败：写入不完整"));
            return false;
        }
        project_path_ = path;
        project_name_ = QFileInfo(path).completeBaseName();
        if(dirty_){
            dirty_ = false;
            emit dirtyChanged();
        }
        emit projectChanged();
        emit toastRequested(QStringLiteral("方案已保存"));
        return true;
    }

    bool StudioController::openProject(const QString& raw_path)
    {
        const QString path = ToLocalPath(raw_path);
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            emit toastRequested(QStringLiteral("打开失败：无法读取文件"));
            return false;
        }
        const QByteArray data = file.readAll();
        file.close();
        if(!document_.load(data)){
            emit toastRequested(QStringLiteral("打开失败：不是有效的 AGV 拓扑文件"));
            return false;
        }
        const auto tools = document_.tools();
        selected_id_ = tools.empty() ? QString() : QString::fromStdString(tools.front()->iid());
        param_tab_ = 0;
        project_path_ = path;
        project_name_ = QFileInfo(path).completeBaseName();
        dirty_ = false;
        emitDocumentChanged();
        emit tabChanged();
        emit dirtyChanged();
        emit projectChanged();
        emit toastRequested(QStringLiteral("已打开工程：%1").arg(project_name_));
        return true;
    }

    void StudioController::emitDocumentChanged()
    {
        emit nodesChanged();
        emit edgesChanged();
        emit selectedChanged();
        emit paramsChanged();
    }

    void StudioController::markDirty()
    {
        if(dirty_){
            return;
        }
        dirty_ = true;
        emit dirtyChanged();
    }

    void StudioController::resetRunStats()
    {
        last_score_ = 0.97;
        last_x_ = 326;
        last_y_ = 142;
        last_defects_ = 1;
        last_elapsed_ms_ = 23.4;
    }

}
