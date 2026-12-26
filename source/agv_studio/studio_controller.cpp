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
#include "studio_pins.h"
#include "studio_tool.h"
#include "agv_tool_plugin_manager.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include "agile_vision/core/tool_linkage.h"
#include "agile_vision/core/tool_meta.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QUrl>
#include <algorithm>

using agv::core::SinkPin;
using agv::core::SourcePin;
using agv::core::Tool;

namespace agv::studio {

    namespace
    {
        constexpr int kMaxWorld = 8192;

        constexpr int kNodeHeaderHeight = 36;
        constexpr int kNodePinPad = 4;
        constexpr int kNodePinRowHeight = 18;

        QVariantList ToStringList(const std::vector<std::string>& values)
        {
            QVariantList list;
            for(const auto& value : values){
                list.append(QString::fromStdString(value));
            }
            return list;
        }

        QString PinLabel(const Tool& tool, const QString& key, bool input)
        {
            const auto* studio_tool = dynamic_cast<const StudioTool*>(&tool);
            if(studio_tool != nullptr){
                const StudioToolPins& pins = PinsFor(studio_tool->kind());
                const auto& defs = input ? pins.inputs : pins.outputs;
                for(const auto& def : defs){
                    if(key == QString::fromUtf8(def.key)){
                        return QString::fromUtf8(def.label);
                    }
                }
            }
            const agv::core::PinDirection direction = input ? agv::core::PinDirection::kIn : agv::core::PinDirection::kOut;
            for(const auto& pin : tool.pinMetadata()){
                if(pin.direction == direction && key == QString::fromStdString(pin.key)){
                    return QString::fromStdString(pin.alias);
                }
            }
            return QString();
        }

        /// @brief 把框架数据类型转为画布显示名称，与连接兼容校验保持同一真值源。
        QString DataTypeName(agv::core::DataType type)
        {
            switch(type){
                case agv::core::DataType::kInt: return QStringLiteral("Int");
                case agv::core::DataType::kFloat: return QStringLiteral("Float");
                case agv::core::DataType::kBool: return QStringLiteral("Bool");
                case agv::core::DataType::kString: return QStringLiteral("String");
                case agv::core::DataType::kImage: return QStringLiteral("Image");
                case agv::core::DataType::kBytes: return QStringLiteral("Bytes");
                default: return QStringLiteral("Unknown");
            }
        }

        /// @brief 按方向与引脚键取真实数据类型名，用于画布引脚选中提示。
        QString PinDataTypeName(const Tool& tool, const std::string& key, agv::core::PinDirection direction)
        {
            for(const auto& pin : tool.pinMetadata()){
                if(pin.direction == direction && pin.key == key){
                    return DataTypeName(pin.data_type);
                }
            }
            return QStringLiteral("Unknown");
        }

        QString EdgeId(const Tool& from, const QString& from_pin, const Tool& to, const QString& to_pin)
        {
            return QString::fromStdString(from.iid()) + "." + from_pin + "->" + QString::fromStdString(to.iid()) + "." + to_pin;
        }

        /// @brief 把输出引脚的当前数据格式化为 QML 可显示文本；空值返回空串（QML 显示 "—"）。
        QString FormatPinValue(const SourcePin& pin)
        {
            // 在锁内取一份值快照：界面线程读取时不与引擎执行线程争用缓冲。
            const agv::core::DataBufferSnapshot buffer = pin.dataBuffer().snapshot();
            switch(buffer.dataSpec().data_type){
                case agv::core::DataType::kInt: {
                    const auto value = buffer.getIntValue();
                    return value.has_value() ? QString::number(*value) : QString();
                }
                case agv::core::DataType::kFloat: {
                    const auto value = buffer.getFloatValue();
                    return value.has_value() ? QString::number(*value, 'g', 6) : QString();
                }
                case agv::core::DataType::kBool: {
                    const auto value = buffer.getBoolValue();
                    return value.has_value() ? (*value ? QStringLiteral("true") : QStringLiteral("false")) : QString();
                }
                case agv::core::DataType::kString: {
                    const auto value = buffer.getStringValue();
                    return value.has_value() ? QString::fromStdString(*value) : QString();
                }
                case agv::core::DataType::kImage: {
                    const auto value = buffer.getImageHandle();
                    if(!value.has_value() || value->image().width == 0 || value->image().height == 0){
                        return QString();
                    }
                    return QStringLiteral("%1 × %2").arg(value->image().width).arg(value->image().height);
                }
                case agv::core::DataType::kBytes: {
                    const auto value = buffer.getBytesValue();
                    return value.has_value() ? QStringLiteral("%1 B").arg(value->size()) : QString();
                }
                default:
                    return QString();
            }
        }

        QString PinValueKey(const Tool& tool, const QString& key)
        {
            return QString::fromStdString(tool.iid()) + "|" + key;
        }
    }

    StudioController::StudioController(QObject* parent)
        : QObject(parent)
    {
        selected_id_ = QStringLiteral("n2");
        tick_timer_.setInterval(900);
        connect(&tick_timer_, &QTimer::timeout, this, &StudioController::advanceFrame);
        // 单次执行后延迟回到就绪态，给界面留出展示结果的时间。
        single_reset_timer_ = new QTimer(this);
        single_reset_timer_->setSingleShot(true);
        single_reset_timer_->setInterval(1400);
        connect(single_reset_timer_, &QTimer::timeout, this, [this](){
            if(run_mode_ == QStringLiteral("Single")){
                setRunMode(QStringLiteral("Ready"));
            }
        });
        resetRunStats();
        loadToolbox();
    }

    StudioController::~StudioController()
    {
        tick_timer_.stop();
    }

    QVariantList StudioController::toolbox() const
    {
        return document_.pluginToolsVariant();
    }

    void StudioController::loadToolbox()
    {
        const QString dir = QCoreApplication::applicationDirPath();
        document_.loadToolboxPlugins(dir);
        emit toolboxChanged();
    }

    bool StudioController::pluginPanelAvailable() const
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr || dynamic_cast<StudioTool*>(tool) != nullptr){
            return false;
        }
        return document_.findPluginByClsid(tool->getClsGuid()) != nullptr;
    }

    void StudioController::setLanguage(const QString& locale)
    {
        document_.setLanguage(locale);
        emit toolboxChanged();
    }

    QQuickItem* StudioController::createSelectedPluginQuickPanel(QQuickItem* parent)
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr || dynamic_cast<StudioTool*>(tool) != nullptr){
            return nullptr;
        }
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        if(info == nullptr){
            return nullptr;
        }
        return document_.createPluginQuickPanel(QString::fromStdString(info->clsid), tool, parent);
    }

    bool StudioController::pluginPanelHasOwnHeader() const
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr || dynamic_cast<StudioTool*>(tool) != nullptr){
            return false;
        }
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        if(info == nullptr){
            return false;
        }
        return document_.pluginHasQmlPanel(QString::fromStdString(info->clsid));
    }

    QWidget* StudioController::createSelectedPluginPanel(QWidget* parent)
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr || dynamic_cast<StudioTool*>(tool) != nullptr){
            return nullptr;
        }
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        if(info == nullptr){
            return nullptr;
        }
        return document_.createPluginPanel(QString::fromStdString(info->clsid), tool, parent);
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
        if(scheme_view_){
            return list;
        }
        QSet<QString> linked_outputs;
        for(const auto* tool : document_.tools()){
            for(const auto& link : tool->collectSinkLinkages()){
                if(link.source != nullptr){
                    const QString owner_id = QString::fromStdString(link.source->iid());
                    linked_outputs.insert(owner_id + "|" + QString::fromStdString(link.source_key));
                }
            }
        }
        for(const auto* tool : document_.tools()){
            const auto* studio_tool = dynamic_cast<const StudioTool*>(tool);
            if(studio_tool == nullptr){
                continue;
            }
            const ToolSchema* schema = FindSchema(studio_tool->kind());
            if(schema == nullptr){
                continue;
            }
            const auto* const_tool = static_cast<const Tool*>(tool);
            const StudioToolPins& pin_defs = PinsFor(schema->kind);
            QVariantList inputs;
            for(const auto& def : pin_defs.inputs){
                QVariantMap pin;
                const QString key = QString::fromUtf8(def.key);
                pin["key"] = key;
                pin["name"] = QString::fromUtf8(def.label);
                pin["type"] = def.type == StudioPinType::kImage ? "image" : "data";
                pin["dataType"] = PinDataTypeName(*const_tool, def.key, agv::core::PinDirection::kIn);
                const SinkPin* sink = const_tool->getSinkPin(def.key);
                pin["linked"] = sink != nullptr && sink->source() != nullptr;
                inputs.append(pin);
            }
            QVariantList outputs;
            for(const auto& def : pin_defs.outputs){
                QVariantMap pin;
                const QString key = QString::fromUtf8(def.key);
                pin["key"] = key;
                pin["name"] = QString::fromUtf8(def.label);
                pin["type"] = def.type == StudioPinType::kImage ? "image" : "data";
                pin["dataType"] = PinDataTypeName(*const_tool, def.key, agv::core::PinDirection::kOut);
                pin["linked"] = linked_outputs.contains(QString::fromStdString(tool->iid()) + "|" + key);
                outputs.append(pin);
            }
            QVariantMap node;
            node["id"] = QString::fromStdString(tool->iid());
            node["type"] = QString::fromStdString(schema->type_key);
            node["name"] = displayNameOf(*tool, *schema);
            node["sub"] = QString::fromStdString(tool->nameCopy());
            node["x"] = tool->propertyInt("ui.x").value_or(0);
            node["y"] = tool->propertyInt("ui.y").value_or(0);
            node["inputsJson"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(inputs)).toJson(QJsonDocument::Compact));
            node["outputsJson"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(outputs)).toJson(QJsonDocument::Compact));
            const int pin_rows = std::max(1, std::max(static_cast<int>(inputs.size()), static_cast<int>(outputs.size())));
            node["height"] = kNodeHeaderHeight + kNodePinPad * 2 + pin_rows * kNodePinRowHeight;
            node["selected"] = QString::fromStdString(tool->iid()) == selected_id_;
            node["error"] = schema->kind == ToolKind::kDefect;
            list.append(node);
        }
        // 插件工具（非 StudioTool）：由 pinMetadata 生成节点与引脚
        for(const auto* tool : document_.tools()){
            if(dynamic_cast<const StudioTool*>(tool) != nullptr){
                continue;
            }
            const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
            if(info == nullptr){
                continue;
            }
            QVariantList inputs;
            QVariantList outputs;
            for(const auto& pin : tool->pinMetadata()){
                if(pin.key == agv::core::Tool::kStatusPinKey){
                    continue;
                }
                QVariantMap pin_map;
                pin_map["key"] = QString::fromStdString(pin.key);
                pin_map["name"] = QString::fromStdString(pin.alias.empty() ? pin.key : pin.alias);
                pin_map["type"] = pin.data_type == agv::core::DataType::kImage ? "image" : "data";
                pin_map["dataType"] = DataTypeName(pin.data_type);
                if(pin.direction == agv::core::PinDirection::kIn){
                    const SinkPin* sink = tool->getSinkPin(pin.key);
                    pin_map["linked"] = sink != nullptr && sink->source() != nullptr;
                    inputs.append(pin_map);
                }else{
                    pin_map["linked"] = linked_outputs.contains(QString::fromStdString(tool->iid()) + "|" + QString::fromStdString(pin.key));
                    outputs.append(pin_map);
                }
            }
            QVariantMap node;
            const auto title = tool->propertyString("ui.title");
            node["id"] = QString::fromStdString(tool->iid());
            node["type"] = QString::fromStdString(info->type_key);
            node["name"] = (title.has_value() && !title->empty()) ? QString::fromStdString(*title) : QString::fromStdString(info->display_name);
            node["sub"] = QString::fromStdString(tool->nameCopy());
            node["x"] = tool->propertyInt("ui.x").value_or(0);
            node["y"] = tool->propertyInt("ui.y").value_or(0);
            node["inputsJson"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(inputs)).toJson(QJsonDocument::Compact));
            node["outputsJson"] = QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(outputs)).toJson(QJsonDocument::Compact));
            const int pin_rows = std::max(1, std::max(static_cast<int>(inputs.size()), static_cast<int>(outputs.size())));
            node["height"] = kNodeHeaderHeight + kNodePinPad * 2 + pin_rows * kNodePinRowHeight;
            node["selected"] = QString::fromStdString(tool->iid()) == selected_id_;
            node["error"] = false;
            list.append(node);
        }
        return list;
    }

    QVariantList StudioController::edges() const
    {
        QVariantList list;
        if(scheme_view_){
            return list;
        }
        for(const auto* tool : document_.tools()){
            for(const auto& link : tool->collectSinkLinkages()){
                if(!link.isValid() || link.source == nullptr){
                    continue;
                }
                const Tool& owner = *link.source;
                const QString from_pin = QString::fromStdString(link.source_key);
                const QString to_pin = QString::fromStdString(link.sink_key);
                const QString id = EdgeId(owner, from_pin, *tool, to_pin);
                QVariantMap edge;
                edge["id"] = id;
                edge["from"] = QString::fromStdString(owner.iid());
                edge["to"] = QString::fromStdString(tool->iid());
                edge["fromPin"] = from_pin;
                edge["toPin"] = to_pin;
                edge["fromName"] = PinLabel(owner, from_pin, false);
                edge["toName"] = PinLabel(*tool, to_pin, true);
                const auto* owner_studio = dynamic_cast<const StudioTool*>(&owner);
                edge["hot"] = owner_studio != nullptr && owner_studio->kind() == ToolKind::kDefect;
                edge["selected"] = id == selected_edge_;
                list.append(edge);
            }
        }
        return list;
    }

    QVariantList StudioController::paramFields() const
    {
        QVariantList list;
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr){
            return list;
        }
        const ToolSchema* schema = selectedSchema();
        if(schema == nullptr){
            for(const auto& prop : tool->propertyMetadata()){
                if(prop.key.rfind("ui.", 0) == 0){
                    continue;
                }
                QVariantMap item;
                item["key"] = QString::fromStdString(prop.key);
                item["label"] = QString::fromStdString(prop.alias.empty() ? prop.key : prop.alias);
                item["type"] = static_cast<int>(prop.data_type);
                item["min"] = 0;
                item["max"] = 1000000;
                item["step"] = 1;
                item["decimals"] = 0;
                item["unit"] = QString();
                item["options"] = QVariantList();
                int editor = 2;
                if(prop.editor_hint == agv::core::PropertyEditorHint::kFolderPicker){
                    editor = 6;   // 文件夹选择
                }else if(prop.editor_hint == agv::core::PropertyEditorHint::kExtensionMultiSelect){
                    editor = 7;   // 后缀多选
                }else if(prop.data_type == agv::core::DataType::kInt || prop.data_type == agv::core::DataType::kFloat){
                    editor = 0;
                }else if(prop.data_type == agv::core::DataType::kBool){
                    editor = 3;
                }
                item["editor"] = editor;
                switch(prop.data_type){
                    case agv::core::DataType::kInt:
                        item["value"] = tool->propertyInt(prop.key).value_or(0);
                        break;
                    case agv::core::DataType::kFloat:
                        item["value"] = tool->propertyFloat(prop.key).value_or(0.0f);
                        break;
                    case agv::core::DataType::kBool:
                        item["value"] = tool->propertyBool(prop.key).value_or(false);
                        break;
                    default:
                        item["value"] = QString::fromStdString(tool->propertyString(prop.key).value_or(agv::String()));
                        break;
                }
                list.append(item);
            }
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

    QVariantMap StudioController::outputValues() const
    {
        QVariantMap values;
        for(const auto* tool : document_.tools()){
            const auto* const_tool = static_cast<const Tool*>(tool);
            for(const auto& pin : const_tool->pinMetadata()){
                if(pin.direction != agv::core::PinDirection::kOut){
                    continue;
                }
                const SourcePin* source = const_tool->getSourcePin(pin.key);
                if(source == nullptr){
                    continue;
                }
                values.insert(PinValueKey(*const_tool, QString::fromStdString(pin.key)), FormatPinValue(*source));
            }
        }
        return values;
    }

    QVariantList StudioController::selectedOutputs() const
    {
        QVariantList list;
        const Tool* tool = selectedToolPtr();
        if(tool == nullptr){
            return list;
        }
        const auto* studio_tool = dynamic_cast<const StudioTool*>(tool);
        if(studio_tool != nullptr){
            for(const auto& def : PinsFor(studio_tool->kind()).outputs){
                QVariantMap item;
                item["key"] = QString::fromUtf8(def.key);
                item["name"] = QString::fromUtf8(def.label);
                item["type"] = def.type == StudioPinType::kImage ? "image" : "data";
                item["dataType"] = PinDataTypeName(*tool, def.key, agv::core::PinDirection::kOut);
                list.append(item);
            }
            return list;
        }
        for(const auto& pin : tool->pinMetadata()){
            if(pin.direction != agv::core::PinDirection::kOut || pin.key == Tool::kStatusPinKey){
                continue;
            }
            QVariantMap item;
            item["key"] = QString::fromStdString(pin.key);
            item["name"] = QString::fromStdString(pin.alias.empty() ? pin.key : pin.alias);
            item["type"] = pin.data_type == agv::core::DataType::kImage ? "image" : "data";
            item["dataType"] = DataTypeName(pin.data_type);
            list.append(item);
        }
        return list;
    }

    QVariantMap StudioController::selectedTool() const
    {
        QVariantMap map;
        agv::core::Tool* tool = scheme_view_ ? nullptr : selectedToolPtr();
        if(tool == nullptr){
            map["valid"] = false;
            return map;
        }
        const ToolSchema* schema = selectedSchema();
        map["valid"] = true;
        map["id"] = QString::fromStdString(tool->iid());
        map["sub"] = QString::fromStdString(tool->nameCopy());
        if(schema != nullptr){
            map["type"] = QString::fromStdString(schema->type_key);
            map["name"] = displayNameOf(*tool, *schema);
        }else{
            const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
            const auto title = tool->propertyString("ui.title");
            map["type"] = info != nullptr ? QString::fromStdString(info->type_key) : QString();
            map["name"] = (title.has_value() && !title->empty()) ? QString::fromStdString(*title)
                : (info != nullptr ? QString::fromStdString(info->display_name) : QString::fromStdString(tool->nameCopy()));
        }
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
            map["subtitle"] = tr("Frame %1 · Verdict Ready").arg(frame_no_);
        }else{
            map["subtitle"] = tr("Awaiting trigger · No frame");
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

    QVariantList StudioController::flows() const
    {
        QVariantList list;
        const int current = document_.currentFlowIndex();
        for(int i = 0; i < document_.flowCount(); ++i){
            QVariantMap flow;
            flow["index"] = i;
            flow["name"] = QString::fromStdString(document_.flowName(i));
            flow["nodeCount"] = document_.flowNodeCount(i);
            flow["current"] = !scheme_view_ && i == current;
            list.append(flow);
        }
        return list;
    }

    int StudioController::currentFlowIndex() const
    {
        return scheme_view_ ? -1 : document_.currentFlowIndex();
    }

    QVariantMap StudioController::scheme() const
    {
        const SchemeMeta& meta = document_.schemeMeta();
        QVariantMap map;
        map["name"] = QString::fromStdString(meta.name);
        map["version"] = QString::fromStdString(meta.version);
        map["desc"] = QString::fromStdString(meta.desc);
        map["created"] = QString::fromStdString(meta.created);
        map["pcIp"] = QString::fromStdString(meta.pc_ip);
        map["plcIp"] = QString::fromStdString(meta.plc_ip);
        map["port"] = meta.port;
        map["slaveId"] = meta.slave_id;
        map["cycle"] = meta.cycle;
        map["autoSave"] = meta.auto_save;
        map["flowCount"] = document_.flowCount();
        map["toolCount"] = document_.totalToolCount();
        return map;
    }

    QVariantMap StudioController::flowMeta() const
    {
        QVariantMap map;
        if(scheme_view_ || document_.currentFlowIndex() < 0){
            const FlowMeta defaults;
            map["id"] = "SCHEME";
            map["name"] = QString();
            map["version"] = QString::fromStdString(defaults.version);
            map["mode"] = QString::fromStdString(defaults.mode);
            map["desc"] = QString();
            map["retry"] = defaults.retry;
            map["timeout"] = defaults.timeout;
            map["toolCount"] = 0;
            map["edgeCount"] = 0;
            return map;
        }
        const int index = document_.currentFlowIndex();
        const FlowMeta meta = document_.flowMeta(index);
        map["id"] = QStringLiteral("F%1").arg(index + 1);
        map["name"] = QString::fromStdString(document_.flowName(index));
        map["version"] = QString::fromStdString(meta.version);
        map["mode"] = QString::fromStdString(meta.mode);
        map["desc"] = QString::fromStdString(meta.desc);
        map["retry"] = meta.retry;
        map["timeout"] = meta.timeout;
        map["toolCount"] = document_.flowNodeCount(index);
        map["edgeCount"] = document_.flowEdgeCount(index);
        return map;
    }

    void StudioController::notify(const QString& text)
    {
        emit toastRequested(text);
    }

    void StudioController::selectNode(const QString& id)
    {
        if(scheme_view_){
            return;
        }
        if(id.isEmpty()){
            clearSelection();
            return;
        }
        if(!selected_edge_.isEmpty()){
            selected_edge_.clear();
            emit selectedEdgeChanged();
            emit edgesChanged();
        }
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
        emit edgesChanged();
    }

    void StudioController::clearSelection()
    {
        const bool had_edge = !selected_edge_.isEmpty();
        if(selected_id_.isEmpty() && !had_edge){
            return;
        }
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        if(had_edge){
            emit selectedEdgeChanged();
        }
        emit selectedChanged();
        emit paramsChanged();
        emit nodesChanged();
        emit edgesChanged();
        emit tabChanged();
        emit flowMetaChanged();
    }

    void StudioController::selectEdge(const QString& id)
    {
        if(scheme_view_ || id.isEmpty()){
            return;
        }
        bool found = false;
        for(const auto& edge : edges()){
            if(edge.toMap().value("id").toString() == id){
                found = true;
                break;
            }
        }
        if(!found){
            return;
        }
        if(selected_id_.isEmpty() && selected_edge_ == id){
            return;
        }
        selected_id_.clear();
        selected_edge_ = id;
        param_tab_ = 0;
        emit selectedEdgeChanged();
        emit selectedChanged();
        emit paramsChanged();
        emit nodesChanged();
        emit edgesChanged();
        emit tabChanged();
        emit flowMetaChanged();
    }

    void StudioController::deleteSelectedEdge()
    {
        if(selected_edge_.isEmpty()){
            emit toastRequested(tr("Select a connection first"));
            return;
        }
        QVariantMap target;
        for(const auto& edge : edges()){
            if(edge.toMap().value("id").toString() == selected_edge_){
                target = edge.toMap();
                break;
            }
        }
        if(target.isEmpty()){
            selected_edge_.clear();
            emit selectedEdgeChanged();
            emit edgesChanged();
            return;
        }
        document_.disconnectPins(target.value("to").toString().toStdString(), target.value("toPin").toString().toStdString());
        selected_edge_.clear();
        markDirty();
        emit selectedEdgeChanged();
        emitDocumentChanged();
        emit toastRequested(tr("Connection deleted"));
    }

    bool StudioController::connectPins(const QString& fromId, const QString& fromPin,
        const QString& toId, const QString& toPin)
    {
        if(scheme_view_){
            emit toastRequested(tr("Select a process first"));
            return false;
        }
        if(running_){
            emit toastRequested(tr("Cannot edit connections while running"));
            return false;
        }
        if(fromId == toId){
            emit toastRequested(tr("Cannot connect a tool's input to its own output"));
            return false;
        }
        bool duplicate = false;
        bool replaced = false;
        for(const auto& edge : edges()){
            const QVariantMap map = edge.toMap();
            if(map.value("to").toString() != toId || map.value("toPin").toString() != toPin){
                continue;
            }
            if(map.value("from").toString() == fromId && map.value("fromPin").toString() == fromPin){
                duplicate = true;
            }else{
                replaced = true;
            }
        }
        if(duplicate){
            emit toastRequested(tr("Connection already exists"));
            return false;
        }
        if(!document_.connectPins(fromId.toStdString(), fromPin.toStdString(), toId.toStdString(), toPin.toStdString())){
            emit toastRequested(tr("Incompatible pin data types"));
            return false;
        }
        selected_edge_.clear();
        markDirty();
        emit selectedEdgeChanged();
        emitDocumentChanged();
        emit toastRequested(replaced ? tr("Input pin had a connection; replaced") : tr("Connection created"));
        return true;
    }

    void StudioController::moveNode(const QString& id, int x, int y)
    {
        if(scheme_view_){
            return;
        }
        agv::core::Tool* tool = document_.findTool(id.toStdString());
        if(tool == nullptr){
            return;
        }
        const int clamped_x = std::clamp(x, 0, kMaxWorld);
        const int clamped_y = std::clamp(y, 0, kMaxWorld);
        if(tool->propertyInt("ui.x").value_or(0) == clamped_x && tool->propertyInt("ui.y").value_or(0) == clamped_y){
            return;
        }
        tool->setPropertyInt("ui.x", clamped_x);
        tool->setPropertyInt("ui.y", clamped_y);
        markDirty();
    }

    void StudioController::addTool(const QString& type, const QString& title, const QString& prefix, int x, int y)
    {
        if(scheme_view_){
            emit toastRequested(tr("Scheme view active. Select a process first"));
            return;
        }
        agv::core::Tool* tool = nullptr;
        QString display_name = title;
        const ToolSchema* schema = FindSchemaByType(type.toStdString());
        if(schema != nullptr){
            tool = document_.addTool(*schema, x, y);
            if(tool != nullptr && !title.isEmpty() && title.toStdString() != schema->display_name){
                tool->setPropertyString("ui.title", title.toStdString());
            }
            if(tool != nullptr && !prefix.isEmpty()){
                tool->setName(document_.uniqueName(prefix.toStdString()));
            }
            if(display_name.isEmpty()){
                display_name = QString::fromStdString(schema->display_name);
            }
        }else{
            const AgvToolPluginInfo* info = document_.findPluginByType(type.toStdString());
            if(info == nullptr){
                emit toastRequested(tr("Unknown tool type: %1").arg(type));
                return;
            }
            tool = document_.addPluginTool(info->clsid, prefix.toStdString(), title.toStdString(), x, y);
            if(display_name.isEmpty()){
                display_name = QString::fromStdString(info->display_name);
            }
        }
        if(tool == nullptr){
            return;
        }
        selected_id_ = QString::fromStdString(tool->iid());
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(tr("Added %1; node not connected").arg(display_name));
    }

    void StudioController::deleteSelected()
    {
        if(scheme_view_ || document_.tools().size() <= 1){
            emit toastRequested(tr("Keep at least one tool"));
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
        selected_edge_.clear();
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(tr("Deleted %1").arg(removed));
    }

    void StudioController::autoLayout(int columns)
    {
        const auto tools = document_.tools();
        if(tools.empty()){
            emit toastRequested(tr("No tools to arrange"));
            return;
        }
        const int cols = std::clamp(columns, 2, 6);
        for(size_t i = 0; i < tools.size(); ++i){
            const int column = static_cast<int>(i) % cols;
            const int row = static_cast<int>(i) / cols;
            tools[i]->setPropertyInt("ui.x", 16 + column * (132 + 44));
            tools[i]->setPropertyInt("ui.y", 16 + row * (104 + 32));
        }
        markDirty();
        emit nodesChanged();
        emit toastRequested(tr("Nodes auto-arranged"));
    }

    void StudioController::switchFlow(int index)
    {
        if(!canSwitchFlow()){
            emit toastRequested(tr("Cannot switch process while running. Stop first"));
            return;
        }
        if(index < 0){
            if(scheme_view_){
                return;
            }
            scheme_view_ = true;
        }else{
            if(!scheme_view_ && index == document_.currentFlowIndex() && selected_id_.isEmpty()){
                return;
            }
            if(!document_.setCurrentFlow(index)){
                return;
            }
            scheme_view_ = false;
        }
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        // 切换流程时三态复位为就绪（守卫已确保当前为就绪，这里显式清理残留定时器）。
        tick_timer_.stop();
        single_reset_timer_->stop();
        setRunMode(QStringLiteral("Ready"));
        emitDocumentChanged();
        emit tabChanged();
        if(scheme_view_){
            emit toastRequested(tr("Switched to scheme view · process canvas cleared"));
        }else{
            emit toastRequested(tr("Switched to %1").arg(QString::fromStdString(document_.flowName(index))));
        }
    }

    void StudioController::createFlow()
    {
        scheme_view_ = false;
        const QString name = tr("Untitled Process %1").arg(document_.flowCount() + 1);
        const int index = document_.createFlow(name.toStdString());
        if(index < 0){
            return;
        }
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(tr("Created process: %1").arg(name));
    }

    void StudioController::deleteFlow()
    {
        if(scheme_view_){
            emit toastRequested(tr("Scheme view active. Select a process first"));
            return;
        }
        if(document_.flowCount() <= 1){
            emit toastRequested(tr("Keep at least one process"));
            return;
        }
        const QString removed = QString::fromStdString(document_.flowName(document_.currentFlowIndex()));
        if(!document_.deleteFlow(document_.currentFlowIndex())){
            return;
        }
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        markDirty();
        emitDocumentChanged();
        emit tabChanged();
        emit toastRequested(tr("Deleted process: %1").arg(removed));
    }

    void StudioController::setSchemeValue(const QString& key, const QVariant& value)
    {
        SchemeMeta meta = document_.schemeMeta();
        const std::string field_key = key.toStdString();
        if(field_key == "name"){
            meta.name = value.toString().toStdString();
        }else if(field_key == "version"){
            meta.version = value.toString().toStdString();
        }else if(field_key == "desc"){
            meta.desc = value.toString().toStdString();
        }else if(field_key == "pcIp"){
            meta.pc_ip = value.toString().toStdString();
        }else if(field_key == "plcIp"){
            meta.plc_ip = value.toString().toStdString();
        }else if(field_key == "port"){
            meta.port = value.toInt();
        }else if(field_key == "slaveId"){
            meta.slave_id = value.toInt();
        }else if(field_key == "cycle"){
            meta.cycle = value.toInt();
        }else if(field_key == "autoSave"){
            meta.auto_save = value.toBool();
        }else{
            return;
        }
        document_.setSchemeMeta(meta);
        markDirty();
        emit schemeChanged();
    }

    void StudioController::setFlowMetaValue(const QString& key, const QVariant& value)
    {
        if(scheme_view_ || document_.currentFlowIndex() < 0){
            return;
        }
        const int index = document_.currentFlowIndex();
        const std::string field_key = key.toStdString();
        if(field_key == "name"){
            QString name = value.toString().trimmed();
            if(name.isEmpty()){
                name = tr("Untitled Process");
            }
            document_.setFlowName(index, name.toStdString());
            emit flowsChanged();
        }else{
            FlowMeta meta = document_.flowMeta(index);
            if(field_key == "version"){
                meta.version = value.toString().toStdString();
            }else if(field_key == "mode"){
                meta.mode = value.toString().toStdString();
            }else if(field_key == "desc"){
                meta.desc = value.toString().toStdString();
            }else if(field_key == "retry"){
                meta.retry = value.toInt();
            }else if(field_key == "timeout"){
                meta.timeout = value.toBool();
            }else{
                return;
            }
            document_.setFlowMeta(index, meta);
        }
        markDirty();
        emit flowMetaChanged();
    }

    void StudioController::resetScheme()
    {
        document_.resetSchemeMeta();
        markDirty();
        emit schemeChanged();
        emit toastRequested(tr("Scheme properties reset"));
    }

    void StudioController::resetFlowMeta()
    {
        if(scheme_view_ || document_.currentFlowIndex() < 0){
            return;
        }
        document_.resetFlowMeta(document_.currentFlowIndex());
        markDirty();
        emit flowMetaChanged();
        emit toastRequested(tr("Process properties reset"));
    }

    void StudioController::applyScheme()
    {
        markDirty();
        emit toastRequested(tr("Scheme properties applied: %1").arg(QString::fromStdString(document_.schemeMeta().name)));
    }

    void StudioController::applyFlowMeta()
    {
        if(scheme_view_ || document_.currentFlowIndex() < 0){
            return;
        }
        markDirty();
        const QString name = QString::fromStdString(document_.flowName(document_.currentFlowIndex()));
        emit toastRequested(tr("Process properties applied: %1").arg(name));
    }

    void StudioController::setParamTab(int tab)
    {
        const int clamped = std::clamp(tab, 0, 3);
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
        if(tool == nullptr){
            return;
        }
        const ToolSchema* schema = selectedSchema();
        if(schema == nullptr){
            const std::string prop_key = key.toStdString();
            for(const auto& prop : tool->propertyMetadata()){
                if(prop.key != prop_key){
                    continue;
                }
                switch(prop.data_type){
                    case agv::core::DataType::kInt:
                        tool->setPropertyInt(prop_key, value.toInt());
                        break;
                    case agv::core::DataType::kFloat:
                        tool->setPropertyFloat(prop_key, value.toFloat());
                        break;
                    case agv::core::DataType::kBool:
                        tool->setPropertyBool(prop_key, value.toBool());
                        break;
                    default:
                        tool->setPropertyString(prop_key, value.toString().toStdString());
                        break;
                }
                markDirty();
                return;
            }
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
        if(tool == nullptr){
            return;
        }
        const ToolSchema* schema = selectedSchema();
        if(schema == nullptr){
            for(const auto& prop : tool->propertyMetadata()){
                if(prop.key.rfind("ui.", 0) == 0){
                    continue;
                }
                tool->resetProperty(prop.key);
            }
            markDirty();
            emit paramsChanged();
            emit toastRequested(tr("Parameters reset"));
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
        emit toastRequested(tr("Parameters reset"));
    }

    void StudioController::applyParams()
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr){
            return;
        }
        const ToolSchema* schema = selectedSchema();
        const QString name = schema != nullptr ? displayNameOf(*tool, *schema) : QString::fromStdString(tool->nameCopy());
        markDirty();
        emit toastRequested(tr("Parameters applied to %1").arg(name));
    }

    void StudioController::runOnce()
    {
        if(scheme_view_){
            emit toastRequested(tr("Scheme view active. Select a process first"));
            return;
        }
        // Single 只是上一帧的展示态（advanceFrame 同步完成），允许连续点击逐步前进；仅循环执行时需要先停。
        if(run_mode_ == QStringLiteral("Looping")){
            emit toastRequested(tr("Stop the current run before a single shot"));
            return;
        }
        single_reset_timer_->stop();
        setRunMode(QStringLiteral("Single"));
        advanceFrame();
        if(run_mode_ == QStringLiteral("Single")){
            single_reset_timer_->start();
        }
        emit toastRequested(tr("Single run finished"));
    }

    void StudioController::toggleLoop()
    {
        if(scheme_view_){
            emit toastRequested(tr("Scheme view active. Select a process first"));
            return;
        }
        if(run_mode_ == QStringLiteral("Looping")){
            tick_timer_.stop();
            setRunMode(QStringLiteral("Ready"));
            emit toastRequested(tr("Loop stopped"));
            return;
        }
        single_reset_timer_->stop();
        setRunMode(QStringLiteral("Looping"));
        tick_timer_.start();
        emit toastRequested(tr("Loop started"));
    }

    void StudioController::stopRun()
    {
        const bool was_active = run_mode_ != QStringLiteral("Ready");
        tick_timer_.stop();
        single_reset_timer_->stop();
        setRunMode(QStringLiteral("Ready"));
        if(was_active){
            emit toastRequested(tr("Stopped"));
        }else{
            emit toastRequested(tr("Process stopped"));
        }
    }

    void StudioController::advanceFrame()
    {
        if(scheme_view_){
            return;
        }
        if(!document_.runFrame()){
            tick_timer_.stop();
            single_reset_timer_->stop();
            setRunMode(QStringLiteral("Ready"));
            // 失败的帧也可能已推进上游工具（如图像源），仍要刷新运行值。
            emit outputValuesChanged();
            emit toastRequested(tr("Process failed. Check connections"));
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
        emit frameChanged();
        emit statsChanged();
        emit outputValuesChanged();
    }

    void StudioController::newProject()
    {
        tick_timer_.stop();
        single_reset_timer_->stop();
        scheme_view_ = false;
        run_mode_ = QStringLiteral("Ready");
        running_ = false;
        document_.buildBlankProject();
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        project_name_ = tr("Untitled Scheme");
        project_path_.clear();
        frame_no_ = 0;
        count_ok_ = 0;
        count_ng_ = 0;
        last_ok_ = true;
        last_score_ = 0.0;
        last_defects_ = 0;
        last_elapsed_ms_ = 0.0;
        frame_valid_ = false;
        run_state_ = tr("Ready");
        dirty_ = true;
        emitDocumentChanged();
        emit tabChanged();
        emit frameChanged();
        emit statsChanged();
        emit runningChanged();
        emit runStateChanged();
        emit runModeChanged();
        emit dirtyChanged();
        emit projectChanged();
        emit toastRequested(tr("New project created: Untitled Scheme"));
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
            emit toastRequested(tr("Save failed: current process is empty"));
            return false;
        }
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)){
            emit toastRequested(tr("Save failed: cannot write %1").arg(path));
            return false;
        }
        const qint64 written = file.write(data);
        file.close();
        if(written != data.size()){
            emit toastRequested(tr("Save failed: incomplete write"));
            return false;
        }
        project_path_ = path;
        project_name_ = QFileInfo(path).completeBaseName();
        if(dirty_){
            dirty_ = false;
            emit dirtyChanged();
        }
        emit projectChanged();
        emit toastRequested(tr("Scheme saved"));
        return true;
    }

    bool StudioController::openProject(const QString& raw_path)
    {
        const QString path = ToLocalPath(raw_path);
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){
            emit toastRequested(tr("Open failed: cannot read file"));
            return false;
        }
        const QByteArray data = file.readAll();
        file.close();
        if(!document_.load(data)){
            emit toastRequested(tr("Open failed: not a valid AGV topology file"));
            return false;
        }
        tick_timer_.stop();
        single_reset_timer_->stop();
        scheme_view_ = false;
        run_mode_ = QStringLiteral("Ready");
        running_ = false;
        run_state_ = tr("Ready");
        selected_id_.clear();
        selected_edge_.clear();
        param_tab_ = 0;
        project_path_ = path;
        project_name_ = QFileInfo(path).completeBaseName();
        dirty_ = false;
        emitDocumentChanged();
        emit tabChanged();
        emit runningChanged();
        emit runStateChanged();
        emit runModeChanged();
        emit dirtyChanged();
        emit projectChanged();
        emit toastRequested(tr("Project opened: %1").arg(project_name_));
        return true;
    }

    void StudioController::emitDocumentChanged()
    {
        emit nodesChanged();
        emit edgesChanged();
        emit selectedEdgeChanged();
        emit selectedChanged();
        emit paramsChanged();
        emit flowsChanged();
        emit schemeChanged();
        emit flowMetaChanged();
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

    void StudioController::setRunMode(const QString& mode)
    {
        if(run_mode_ == mode){
            return;
        }
        run_mode_ = mode;
        running_ = (mode == QStringLiteral("Looping"));
        if(mode == QStringLiteral("Looping")){
            run_state_ = tr("Looping");
        }else if(mode == QStringLiteral("Single")){
            run_state_ = tr("Single Run");
        }else{
            run_state_ = tr("Ready");
        }
        emit runningChanged();
        emit runStateChanged();
        emit runModeChanged();
        emit statsChanged();
    }

    bool StudioController::canSwitchFlow() const
    {
        return run_mode_ == QStringLiteral("Ready");
    }

}
