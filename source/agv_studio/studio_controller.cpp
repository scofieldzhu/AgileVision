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
#include "agv_tool_plugin_manager.h"
#include "agv_uikit/source_pin_tree.h"
#include "core_source_pin_adapter.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include "agile_vision/core/tool_linkage.h"
#include "agile_vision/core/tool_meta.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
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

        /// @brief 格式文本中的首个有效占位符：起止下标（含 % 与转换符）及转换符。
        struct NumberTextConversion
        {
            int begin = -1;
            int end = -1;
            QChar code;
        };

        /// @brief 解析格式文本中首个有效占位符（%d/%f/%s 等）；"%%" 视为转义并跳过，无有效占位符时返回 false。
        bool FindNumberTextConversion(const QString& format_text, NumberTextConversion* conversion)
        {
            for(int i = 0; i < format_text.size(); ++i){
                if(format_text.at(i) != QLatin1Char('%')){
                    continue;
                }
                const int begin = i;
                int next = i + 1;
                if(next >= format_text.size()){
                    break;
                }
                if(format_text.at(next) == QLatin1Char('%')){
                    ++i;
                    continue;
                }
                while(next < format_text.size() && QStringLiteral("-+ #0").contains(format_text.at(next))){
                    ++next;
                }
                while(next < format_text.size() && format_text.at(next).isDigit()){
                    ++next;
                }
                if(next < format_text.size() && format_text.at(next) == QLatin1Char('.')){
                    ++next;
                    while(next < format_text.size() && format_text.at(next).isDigit()){
                        ++next;
                    }
                }
                if(next >= format_text.size()){
                    break;
                }
                const QChar conv = format_text.at(next);
                if(QStringLiteral("diuoxXfFeEgGs").contains(conv)){
                    if(conversion != nullptr){
                        conversion->begin = begin;
                        conversion->end = next + 1;
                        conversion->code = conv;
                    }
                    return true;
                }
                i = next;
            }
            return false;
        }

        /// @brief 解析格式文本中首个有效占位符对应的数据类型（%d→INT、%f→FLOAT、%s→STRING）。
        /// 识别失败返回 false，出参保持为“全部禁止”。
        bool NumberTextFormatFilter(const QString& format_text, agv::uikit::SourcePinTypeFilter* filter)
        {
            NumberTextConversion conversion;
            if(!FindNumberTextConversion(format_text, &conversion)){
                return false;
            }
            if(QStringLiteral("diuoxX").contains(conversion.code)){
                filter->allow_int = true;
                return true;
            }
            if(QStringLiteral("fFeEgG").contains(conversion.code)){
                filter->allow_float = true;
                return true;
            }
            filter->allow_string = true;
            return true;
        }

        /// @brief 读取标量引脚当前值文本；无可用值返回 false。
        bool ReadSourcePinScalarText(const SourcePin& source, QString* text)
        {
            const agv::core::DataBufferSnapshot buffer = source.dataBuffer().snapshot();
            switch(buffer.dataSpec().data_type){
                case agv::core::DataType::kInt: {
                    const auto value = buffer.getIntValue();
                    if(!value.has_value()){
                        return false;
                    }
                    *text = QString::number(*value);
                    return true;
                }
                case agv::core::DataType::kFloat: {
                    const auto value = buffer.getFloatValue();
                    if(!value.has_value()){
                        return false;
                    }
                    *text = QString::number(*value, 'g', 6);
                    return true;
                }
                case agv::core::DataType::kBool: {
                    const auto value = buffer.getBoolValue();
                    if(!value.has_value()){
                        return false;
                    }
                    *text = *value ? QStringLiteral("1") : QStringLiteral("0");
                    return true;
                }
                case agv::core::DataType::kString: {
                    const auto value = buffer.getStringValue();
                    if(!value.has_value()){
                        return false;
                    }
                    *text = QString::fromStdString(*value);
                    return true;
                }
                default:
                    return false;
            }
        }

        /// @brief 去掉 printf 占位符里的长度修饰符（h/l/L/q/j/z/t），使转换符与实参类型一一对应。
        QString StripLengthModifier(const QString& spec)
        {
            QString stripped;
            for(const QChar ch : spec){
                if(QStringLiteral("hlLqjzt").contains(ch)){
                    continue;
                }
                stripped.append(ch);
            }
            return stripped;
        }

        /// @brief 按格式文本占位符格式化绑定值；格式无有效占位符或类型不匹配时回退原始值文本。
        QString FormatNumberTextValue(const QString& format_text, const QString& raw_text, const SourcePin& source)
        {
            NumberTextConversion conversion;
            if(!FindNumberTextConversion(format_text, &conversion)){
                return raw_text;
            }
            const QByteArray spec = StripLengthModifier(format_text.mid(conversion.begin, conversion.end - conversion.begin)).toLatin1();
            const bool integer_code = QStringLiteral("diuoxX").contains(conversion.code);
            const bool float_code = QStringLiteral("fFeEgG").contains(conversion.code);
            const agv::core::DataBufferSnapshot buffer = source.dataBuffer().snapshot();
            const agv::core::DataType data_type = buffer.dataSpec().data_type;
            QString formatted;
            if(integer_code && data_type == agv::core::DataType::kInt){
                const auto value = buffer.getIntValue();
                if(!value.has_value()){
                    return raw_text;
                }
                if(conversion.code == QLatin1Char('d') || conversion.code == QLatin1Char('i')){
                    formatted = QString::asprintf(spec.constData(), static_cast<int>(*value));
                }else{
                    formatted = QString::asprintf(spec.constData(), static_cast<unsigned int>(*value));
                }
            }else if(float_code && (data_type == agv::core::DataType::kFloat || data_type == agv::core::DataType::kInt)){
                double value = 0.0;
                if(data_type == agv::core::DataType::kFloat){
                    const auto v = buffer.getFloatValue();
                    if(!v.has_value()){
                        return raw_text;
                    }
                    value = static_cast<double>(*v);
                }else{
                    const auto v = buffer.getIntValue();
                    if(!v.has_value()){
                        return raw_text;
                    }
                    value = static_cast<double>(*v);
                }
                formatted = QString::asprintf(spec.constData(), value);
            }else if(conversion.code == QLatin1Char('s')){
                formatted = QString::asprintf(spec.constData(), raw_text.toUtf8().constData());
            }else{
                return raw_text;
            }
            return format_text.left(conversion.begin) + formatted + format_text.mid(conversion.end);
        }

        /// @brief 用示例值（整数 1234 / 浮点 12.34 / 字符串 abc）套用格式文本生成预览；无有效占位符返回空串。
        QString FormatNumberTextSample(const QString& format_text)
        {
            NumberTextConversion conversion;
            if(!FindNumberTextConversion(format_text, &conversion)){
                return QString();
            }
            const QByteArray spec = StripLengthModifier(format_text.mid(conversion.begin, conversion.end - conversion.begin)).toLatin1();
            QString formatted;
            if(QStringLiteral("diuoxX").contains(conversion.code)){
                if(conversion.code == QLatin1Char('d') || conversion.code == QLatin1Char('i')){
                    formatted = QString::asprintf(spec.constData(), 1234);
                }else{
                    formatted = QString::asprintf(spec.constData(), 1234u);
                }
            }else if(QStringLiteral("fFeEgG").contains(conversion.code)){
                formatted = QString::asprintf(spec.constData(), 12.34);
            }else{
                formatted = QString::asprintf(spec.constData(), "abc");
            }
            return format_text.left(conversion.begin) + formatted + format_text.mid(conversion.end);
        }

        /// @brief 用户界面数据链接允许的数据类型：数值文本按格式文本占位符决定（%d→INT、%f→FLOAT、%s→STRING，
        /// 格式文本无有效占位符时回退为 INT/FLOAT），状态文本只接受 BOOL。
        agv::uikit::SourcePinTypeFilter UiLinkTypeFilter(const QString& control_type, const QString& format_text)
        {
            agv::uikit::SourcePinTypeFilter filter;
            filter.allow_bool = false;
            filter.allow_int = false;
            filter.allow_float = false;
            filter.allow_string = false;
            if(control_type == QStringLiteral("numberText")){
                if(!NumberTextFormatFilter(format_text, &filter)){
                    filter.allow_int = true;
                    filter.allow_float = true;
                }
            }else if(control_type == QStringLiteral("statusText")){
                filter.allow_bool = true;
            }else{
                filter.allow_bool = true;
                filter.allow_int = true;
                filter.allow_float = true;
                filter.allow_string = true;
            }
            return filter;
        }

        bool UiControlSupportsDataLink(const QString& control_type)
        {
            return control_type == QStringLiteral("numberText") || control_type == QStringLiteral("statusText");
        }

        constexpr int kNodeHeaderHeight = 36;
        constexpr int kNodePinPad = 4;
        constexpr int kNodePinRowHeight = 18;

        QString PinLabel(const Tool& tool, const QString& key, bool input)
        {
            const agv::core::PinDirection direction = input ? agv::core::PinDirection::kIn : agv::core::PinDirection::kOut;
            for(const auto& pin : tool.pinMetadata()){
                if(pin.direction == direction && key == QString::fromStdString(pin.key)){
                    return QString::fromStdString(pin.alias);
                }
            }
            return QString();
        }

        /// @brief 节点标题：工具实例名（agv::core::Tool::name），如 IMAGE_SOURCE_01。
        QString ToolInstanceName(const Tool& tool)
        {
            return QString::fromStdString(tool.nameCopy());
        }

        /// @brief 节点第二层显示文本：优先插件元数据 displayName，其次工具自定义标题 ui.title；均无返回空串。
        QString ToolTypeDisplayName(const Tool& tool, const AgvToolPluginInfo* info)
        {
            if(info != nullptr && !info->display_name.empty()){
                return QString::fromStdString(info->display_name);
            }
            const auto title = tool.propertyString("ui.title");
            if(title.has_value() && !title->empty()){
                return QString::fromStdString(*title);
            }
            return QString();
        }

        /// @brief 提示文案用的工具显示名：优先功能显示名，无则回退工具实例名。
        QString ToolDisplayName(const Tool& tool, const AgvToolPluginInfo* info)
        {
            const QString type_name = ToolTypeDisplayName(tool, info);
            return type_name.isEmpty() ? ToolInstanceName(tool) : type_name;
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
        // 启动时不预选任何示例节点，流程画布保持空流程。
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
        document_.setToolNameChangedHandler([this](){
            onToolRenamed();
        });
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
        if(tool == nullptr){
            return false;
        }
        return document_.findPluginByClsid(tool->getClsGuid()) != nullptr;
    }

    void StudioController::setLanguage(const QString& locale)
    {
        document_.setLanguage(locale);
        emit toolboxChanged();
    }

    void StudioController::toggleUiLanguage()
    {
        const QString next = ui_language_ == QStringLiteral("zh_CN")
            ? QStringLiteral("en") : QStringLiteral("zh_CN");
        emit uiLanguageChangeRequested(next);
    }

    void StudioController::confirmUiLanguage(const QString& locale)
    {
        ui_language_ = locale;
        emit uiLanguageChanged();
        setLanguage(locale);
    }

    QQuickItem* StudioController::createSelectedPluginQuickPanel(QQuickItem* parent)
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr){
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
        if(tool == nullptr){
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
        if(tool == nullptr){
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
            node["id"] = QString::fromStdString(tool->iid());
            node["type"] = QString::fromStdString(info->type_key);
            node["icon"] = QString::fromStdString(info->icon);
            node["name"] = ToolInstanceName(*tool);
            node["sub"] = ToolTypeDisplayName(*tool, info);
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
                edge["hot"] = false;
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
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        map["valid"] = true;
        map["id"] = QString::fromStdString(tool->iid());
        map["sub"] = ToolTypeDisplayName(*tool, info);
        map["type"] = info != nullptr ? QString::fromStdString(info->type_key) : QString();
        map["name"] = ToolInstanceName(*tool);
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
        const AgvToolPluginInfo* info = document_.findPluginByType(type.toStdString());
        if(info == nullptr){
            emit toastRequested(tr("Unknown tool type: %1").arg(type));
            return;
        }
        agv::core::Tool* tool = document_.addPluginTool(info->clsid, prefix.toStdString(), title.toStdString(), x, y);
        if(tool == nullptr){
            return;
        }
        QString display_name = title;
        if(display_name.isEmpty()){
            display_name = QString::fromStdString(info->display_name);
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
        if(scheme_view_){
            emit toastRequested(tr("Scheme view active. Select a process first"));
            return;
        }
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr){
            emit toastRequested(tr("Select a node first"));
            return;
        }
        if(document_.tools().size() <= 1){
            emit toastRequested(tr("Keep at least one tool"));
            return;
        }
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        const QString removed = ToolDisplayName(*tool, info);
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
        if(tool == nullptr){
            return;
        }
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
    }

    void StudioController::resetParams()
    {
        agv::core::Tool* tool = selectedToolPtr();
        if(tool == nullptr){
            return;
        }
        for(const auto& prop : tool->propertyMetadata()){
            if(prop.key.rfind("ui.", 0) == 0){
                continue;
            }
            tool->resetProperty(prop.key);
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
        const AgvToolPluginInfo* info = document_.findPluginByClsid(tool->getClsGuid());
        const QString name = ToolDisplayName(*tool, info);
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
        QElapsedTimer timer;
        timer.start();
        if(!document_.runFrame()){
            tick_timer_.stop();
            single_reset_timer_->stop();
            setRunMode(QStringLiteral("Ready"));
            // 失败的帧也可能已推进上游工具（如图像源），仍要刷新运行值与界面绑定数据。
            refreshUiRuntimeValues();
            emit outputValuesChanged();
            emit toastRequested(tr("Process failed. Check connections"));
            return;
        }
        ++frame_no_;
        last_ok_ = true;
        last_score_ = 0.0;
        last_x_ = 0;
        last_y_ = 0;
        last_defects_ = 0;
        last_elapsed_ms_ = static_cast<double>(timer.elapsed());
        frame_valid_ = true;
        ++count_ok_;
        refreshUiRuntimeValues();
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
        refreshUiRuntimeValues();
        emit nodesChanged();
        emit edgesChanged();
        emit selectedEdgeChanged();
        emit selectedChanged();
        emit paramsChanged();
        emit flowsChanged();
        emit schemeChanged();
        emit flowMetaChanged();
        emit uiControlsChanged();
        emit uiScreenBgChanged();
    }

    void StudioController::markDirty()
    {
        if(dirty_){
            return;
        }
        dirty_ = true;
        emit dirtyChanged();
    }

    void StudioController::onToolRenamed()
    {
        markDirty();
        emit nodesChanged();
        emit selectedChanged();
    }

    void StudioController::resetRunStats()
    {
        last_score_ = 0.0;
        last_x_ = 0;
        last_y_ = 0;
        last_defects_ = 0;
        last_elapsed_ms_ = 0.0;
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

    // ---------- 用户界面编辑：代理文档中的运行画面控件模型 ----------
    QVariantList StudioController::uiControls() const
    {
        return document_.uiControls();
    }

    void StudioController::refreshUiRuntimeValues()
    {
        QVariantMap values;
        const agv::core::Process* process = document_.currentProcess();
        if(process != nullptr){
            for(const QVariant& entry : document_.uiControls()){
                const QVariantMap control = entry.toMap();
                const QString id = control.value("id").toString();
                const QString type = control.value("type").toString();
                const QVariantMap prop = control.value("prop").toMap();
                const QString link = prop.value("link").toString().trimmed();
                if(id.isEmpty() || link.isEmpty()){
                    continue;
                }
                if(type == QStringLiteral("numberText")){
                    const QString format_text = prop.value("format").toString();
                    const agv::core::SourcePin* source = agv::toolbox::ResolveProcessSourcePinReference(process, link,
                        UiLinkTypeFilter(type, format_text));
                    if(source == nullptr){
                        continue;
                    }
                    QString raw_text;
                    if(!ReadSourcePinScalarText(*source, &raw_text)){
                        continue;
                    }
                    QVariantMap value;
                    value.insert(QStringLiteral("text"), FormatNumberTextValue(format_text, raw_text, *source));
                    values.insert(id, value);
                }else if(type == QStringLiteral("statusText")){
                    const agv::core::SourcePin* source = agv::toolbox::ResolveProcessSourcePinReference(process, link,
                        UiLinkTypeFilter(type, QString()));
                    if(source == nullptr || source->spec().data_type != agv::core::DataType::kBool){
                        continue;
                    }
                    const agv::core::DataBufferSnapshot buffer = source->dataBuffer().snapshot();
                    const std::optional<bool> value = buffer.getBoolValue();
                    if(!value.has_value()){
                        continue;
                    }
                    QVariantMap status;
                    status.insert(QStringLiteral("ok"), value.value());
                    values.insert(id, status);
                }
            }
        }
        if(values == ui_runtime_values_){
            return;
        }
        ui_runtime_values_ = values;
        emit uiRuntimeValuesChanged();
    }

    QString StudioController::uiScreenBg() const
    {
        return document_.uiScreenBg();
    }

    void StudioController::setUiMode(const QString& mode)
    {
        const QString next = mode == QStringLiteral("ui") ? QStringLiteral("ui") : QStringLiteral("flow");
        if(ui_mode_ == next){
            return;
        }
        ui_mode_ = next;
        emit uiModeChanged();
    }

    void StudioController::setUiScreenBg(const QString& color)
    {
        if(document_.uiScreenBg() == color){
            return;
        }
        document_.setUiScreenBg(color);
        markDirty();
        emit uiScreenBgChanged();
    }

    QString StudioController::addUiControl(const QString& type, int x, int y, int w, int h)
    {
        const QString id = document_.addUiControl(type, x, y, w, h);
        markDirty();
        refreshUiRuntimeValues();
        emit uiControlsChanged();
        return id;
    }

    void StudioController::updateUiControlProperty(const QString& id, const QString& key, const QVariant& value)
    {
        document_.updateUiControlProperty(id, key, value);
        if(key == QStringLiteral("format")){
            // 格式文本决定数值文本数据链接允许的数据类型：格式变化后旧链接不再兼容时自动清除。
            for(const QVariant& entry : document_.uiControls()){
                const QVariantMap control = entry.toMap();
                if(control.value("id").toString() != id){
                    continue;
                }
                const QString control_type = control.value("type").toString();
                const QVariantMap prop = control.value("prop").toMap();
                const QString link = prop.value("link").toString();
                if(control_type == QStringLiteral("numberText") && !link.isEmpty()){
                    const agv::core::SourcePin* source = agv::toolbox::ResolveProcessSourcePinReference(document_.currentProcess(), link,
                        UiLinkTypeFilter(control_type, prop.value("format").toString()));
                    if(source == nullptr){
                        document_.updateUiControlProperty(id, QStringLiteral("link"), QString());
                        emit toastRequested(tr("Data link cleared: source type does not match format"));
                    }
                }
                break;
            }
        }
        markDirty();
        refreshUiRuntimeValues();
        emit uiControlsChanged();
    }

    void StudioController::updateUiControlGeometry(const QString& id, int x, int y, int w, int h)
    {
        document_.updateUiControlGeometry(id, x, y, w, h);
        markDirty();
        emit uiControlsChanged();
    }

    void StudioController::deleteUiControl(const QString& id)
    {
        document_.deleteUiControl(id);
        markDirty();
        refreshUiRuntimeValues();
        emit uiControlsChanged();
    }

    void StudioController::bringUiControlToFront(const QString& id)
    {
        document_.bringUiControlToFront(id);
        markDirty();
        emit uiControlsChanged();
    }

    void StudioController::sendUiControlToBack(const QString& id)
    {
        document_.sendUiControlToBack(id);
        markDirty();
        emit uiControlsChanged();
    }

    void StudioController::resetUiScreen()
    {
        document_.resetUiScreen();
        markDirty();
        refreshUiRuntimeValues();
        emit uiControlsChanged();
        emit uiScreenBgChanged();
        emit toastRequested(tr("User interface layout restored"));
    }

    QVariantList StudioController::uiDataLinkTree(const QString& controlType, const QString& formatText) const
    {
        const agv::core::Process* process = document_.currentProcess();
        if(process == nullptr){
            return QVariantList();
        }
        const agv::uikit::SourcePinTreeSnapshot snapshot = agv::toolbox::CaptureProcessSourcePinTree(process);
        return agv::uikit::BuildSourcePinTree(snapshot, UiLinkTypeFilter(controlType, formatText));
    }

    bool StudioController::bindUiControlLink(const QString& controlId, const QString& reference)
    {
        const QVariantList controls = document_.uiControls();
        QVariantMap target;
        bool found = false;
        for(const QVariant& entry : controls){
            QVariantMap control = entry.toMap();
            if(control.value("id").toString() != controlId){
                continue;
            }
            target = control;
            found = true;
            break;
        }
        if(!found){
            emit toastRequested(tr("Control not found"));
            return false;
        }
        const QString control_type = target.value("type").toString();
        if(!UiControlSupportsDataLink(control_type)){
            emit toastRequested(tr("This control does not support data links"));
            return false;
        }
        const QString normalized = reference.trimmed();
        const QVariantMap prop = target.value("prop").toMap();
        const QString current_link = prop.value("link").toString();
        if(normalized == current_link){
            return true;
        }
        if(normalized.isEmpty()){
            document_.updateUiControlProperty(controlId, QStringLiteral("link"), QString());
            markDirty();
            refreshUiRuntimeValues();
            emit uiControlsChanged();
            emit toastRequested(tr("Data link cleared"));
            return true;
        }
        const agv::core::SourcePin* source = agv::toolbox::ResolveProcessSourcePinReference(document_.currentProcess(),
            normalized, UiLinkTypeFilter(control_type, prop.value("format").toString()));
        if(source == nullptr){
            emit toastRequested(tr("Data link rejected: source not found or type mismatch"));
            emit uiControlsChanged();
            return false;
        }
        document_.updateUiControlProperty(controlId, QStringLiteral("link"), normalized);
        markDirty();
        refreshUiRuntimeValues();
        emit uiControlsChanged();
        emit toastRequested(tr("Data link updated: %1").arg(normalized));
        return true;
    }

    QString StudioController::previewUiNumberTextFormat(const QString& formatText, const QString& link) const
    {
        const QString normalized = link.trimmed();
        if(!normalized.isEmpty()){
            const agv::core::SourcePin* source = agv::toolbox::ResolveProcessSourcePinReference(document_.currentProcess(), normalized,
                UiLinkTypeFilter(QStringLiteral("numberText"), formatText));
            if(source != nullptr){
                QString raw_text;
                if(ReadSourcePinScalarText(*source, &raw_text)){
                    return FormatNumberTextValue(formatText, raw_text, *source);
                }
            }
        }
        return FormatNumberTextSample(formatText);
    }

}
