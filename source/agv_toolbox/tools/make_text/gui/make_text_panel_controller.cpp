/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_panel_controller.cpp
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#include "make_text_panel_controller.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool.h"
#include "make_text_tool_contract.h"
#include "source_pin_tree.h"
#include <algorithm>
#include <optional>
#include <QDebug>
#include <QVariantMap>

namespace agv::toolbox::make_text {

    namespace
    {
        const char* const kFamilyTypes[] = {"BOOL", "INT", "FLOAT", "STRING"};

        int FamilyIndexOf(agv::core::DataType type)
        {
            switch(type){
                case agv::core::DataType::kBool: return 0;
                case agv::core::DataType::kInt: return 1;
                case agv::core::DataType::kFloat: return 2;
                case agv::core::DataType::kString: return 3;
                default: return -1;
            }
        }

        struct ResolvedSource
        {
            const agv::core::SourcePin* pin = nullptr;
            int family = -1;
        };

        /// @brief 解析 "工具名.引脚名" 引用并补充各自的输入族索引；支持 Bool/Int/Float/String 全部四类。
        ResolvedSource ResolveReference(const agv::core::Tool* self, const QString& key)
        {
            ResolvedSource resolved;
            const agv::core::SourcePin* source = agv::toolbox::ResolveSourcePinReference(self, key, agv::toolbox::SourcePinTypeFilter{});
            if(source == nullptr){
                return resolved;
            }
            resolved.pin = source;
            resolved.family = FamilyIndexOf(source->spec().data_type);
            return resolved;
        }

        /// @brief 行格式符校验，与逻辑插件保持同一判定：%d / %f / %s / %.1f..%.6f。
        bool IsValidRowFormat(const QString& spec)
        {
            if(spec == QLatin1String(kFormatInt) || spec == QLatin1String(kFormatFloat)
                || spec == QLatin1String(kFormatString)){
                return true;
            }
            const int size = spec.size();
            if(size < 4 || size > 6 || spec.at(0) != QLatin1Char('%') || spec.at(1) != QLatin1Char('.')
                || spec.at(size - 1) != QLatin1Char('f')){
                return false;
            }
            int precision = 0;
            for(int i = 2; i + 1 < size; ++i){
                const QChar ch = spec.at(i);
                if(ch < QLatin1Char('0') || ch > QLatin1Char('9')){
                    return false;
                }
                precision = precision * 10 + (ch.unicode() - '0');
            }
            return precision >= 1 && precision <= 6;
        }

        /// @brief 统计格式文本中 %d / %f / %s / %.Nf 占位符数量，与逻辑插件保持同一判定。
        int CountPlaceholders(const QString& format)
        {
            int count = 0;
            for(int i = 0; i < format.size(); ++i){
                if(format.at(i) != QLatin1Char('%')){
                    continue;
                }
                if(i + 1 >= format.size()){
                    break;
                }
                if(format.at(i + 1) == QLatin1Char('%')){
                    ++i;
                    continue;
                }
                int pos = i + 1;
                if(format.at(pos) == QLatin1Char('.')){
                    ++pos;
                    while(pos < format.size() && format.at(pos).isDigit()){
                        ++pos;
                    }
                }
                if(pos < format.size() && (format.at(pos) == QLatin1Char('d')
                    || format.at(pos) == QLatin1Char('f') || format.at(pos) == QLatin1Char('s'))){
                    ++count;
                    i = pos;
                }
            }
            return count;
        }
    }

    MakeTextPanelController::MakeTextPanelController(agv::core::Tool* tool, QObject* parent)
        : QObject(parent), tool_(tool)
    {
    }

    QString MakeTextPanelController::formatText() const
    {
        if(tool_ == nullptr){
            return QString::fromLatin1(kDefaultFormatText);
        }
        return QString::fromStdString(tool_->propertyString(kFormatText).value_or(agv::String(kDefaultFormatText)));
    }

    void MakeTextPanelController::setFormatText(const QString& value)
    {
        if(tool_ == nullptr || formatText() == value){
            return;
        }
        if(tool_->setPropertyString(kFormatText, value.toStdString())){
            invalidatePreview();
        }else{
            qWarning("MakeText tool panel: cannot update FormatText while tool is running, tool iid=%s", tool_->iid().c_str());
        }
        // 无论写入成功与否都通知界面回读属性真值，避免输入框与工具实际配置脱节。
        emit formatTextChanged();
    }

    QStringList MakeTextPanelController::dataBindings() const
    {
        QStringList bindings;
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            bindings.append(rowBinding(i));
        }
        return bindings;
    }

    QStringList MakeTextPanelController::dataFormats() const
    {
        QStringList formats;
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            const std::optional<agv::String> value = tool_->propertyString(kRowFormats, static_cast<size_t>(i));
            formats.append(QString::fromStdString(value.value_or(agv::String(kFormatInt))));
        }
        return formats;
    }

    QVariantList MakeTextPanelController::dataValues() const
    {
        QVariantList values;
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            values.append(rowValueText(i));
        }
        return values;
    }

    QVariantList MakeTextPanelController::sourceTree() const
    {
        // 数据源树由公共接口生成：流程 → 同流程其他工具 → 符合条件的 SourcePin（四类标量全部允许）。
        return agv::toolbox::BuildSourcePinTree(tool_, agv::toolbox::SourcePinTypeFilter{});
    }

    void MakeTextPanelController::refreshSourceTree()
    {
        emit sourceTreeChanged();
        emit dataValuesChanged();
    }

    int MakeTextPanelController::placeholderCount() const
    {
        return CountPlaceholders(formatText());
    }

    bool MakeTextPanelController::writeLog() const
    {
        return tool_ != nullptr && tool_->propertyBool(kWriteLog).value_or(false);
    }

    bool MakeTextPanelController::hasRun() const
    {
        return has_run_;
    }

    bool MakeTextPanelController::resultOk() const
    {
        return result_ok_;
    }

    QString MakeTextPanelController::resultText() const
    {
        return result_text_;
    }

    void MakeTextPanelController::bindData(int index, const QString& key)
    {
        if(tool_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(key.isEmpty()){
            if(tool_->setPropertyString(kRowData, agv::String(), static_cast<size_t>(index))){
                invalidatePreview();
                notifyDataChanged();
            }
            return;
        }
        const ResolvedSource resolved = ResolveReference(tool_, key);
        if(resolved.pin == nullptr){
            qWarning("MakeText tool panel: cannot resolve upstream output %s", qPrintable(key));
            return;
        }
        if(!tool_->setPropertyString(kRowData, key.toStdString(), static_cast<size_t>(index))){
            return;
        }
        const QString type = QString::fromLatin1(kFamilyTypes[resolved.family]);
        tool_->setPropertyString(kRowFormats, defaultFormatForType(type).toStdString(), static_cast<size_t>(index));
        invalidatePreview();
        notifyDataChanged();
        emit dataFormatsChanged();
    }

    void MakeTextPanelController::setDataFormat(int index, const QString& format)
    {
        if(tool_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(!IsValidRowFormat(format)){
            qWarning("MakeText tool panel: unsupported row format %s", qPrintable(format));
            return;
        }
        if(tool_->setPropertyString(kRowFormats, format.toStdString(), static_cast<size_t>(index))){
            invalidatePreview();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::addData()
    {
        if(tool_ == nullptr || rowCount() >= kMaxDataCount){
            return;
        }
        QStringList data;
        QStringList formats;
        collectRows(&data, &formats);
        data.append(QString());
        formats.append(QString::fromLatin1(kFormatInt));
        if(applyRows(data, formats)){
            invalidatePreview();
            notifyDataChanged();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::removeData(int index)
    {
        const int count = rowCount();
        if(tool_ == nullptr || count <= kMinDataCount || index < 0 || index >= count){
            return;
        }
        QStringList data;
        QStringList formats;
        collectRows(&data, &formats);
        data.removeAt(index);
        formats.removeAt(index);
        if(applyRows(data, formats)){
            invalidatePreview();
            notifyDataChanged();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::moveDataUp(int index)
    {
        if(tool_ == nullptr || index <= 0 || index >= rowCount()){
            return;
        }
        QStringList data;
        QStringList formats;
        collectRows(&data, &formats);
        data.swapItemsAt(index, index - 1);
        formats.swapItemsAt(index, index - 1);
        if(applyRows(data, formats)){
            invalidatePreview();
            notifyDataChanged();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::moveDataDown(int index)
    {
        const int count = rowCount();
        if(tool_ == nullptr || index < 0 || index + 1 >= count){
            return;
        }
        QStringList data;
        QStringList formats;
        collectRows(&data, &formats);
        data.swapItemsAt(index, index + 1);
        formats.swapItemsAt(index, index + 1);
        if(applyRows(data, formats)){
            invalidatePreview();
            notifyDataChanged();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::setWriteLog(bool value)
    {
        if(tool_ == nullptr || writeLog() == value){
            return;
        }
        if(tool_->setPropertyBool(kWriteLog, value)){
            emit writeLogChanged();
        }
    }

    void MakeTextPanelController::runOnce()
    {
        if(tool_ == nullptr){
            return;
        }
        // 试运行直接走逻辑插件的真实实现，结果从输出引脚回读，避免面板另写一套算法。
        const bool ran = tool_->run();
        if(!ran){
            qWarning("MakeText tool panel: tool run() returned false, tool iid=%s", tool_->iid().c_str());
            has_run_ = false;
            result_ok_ = false;
            result_text_.clear();
        }else{
            refreshResult();
            has_run_ = true;
        }
        emit resultChanged();
        emit hasRunChanged();
        emit dataValuesChanged();
        emit sourceTreeChanged();
    }

    void MakeTextPanelController::confirm()
    {
        runOnce();
    }

    void MakeTextPanelController::cancel()
    {
        invalidatePreview();
    }

    void MakeTextPanelController::reset()
    {
        if(tool_ == nullptr){
            return;
        }
        tool_->setPropertyString(kFormatText, kDefaultFormatText);
        tool_->setPropertyBool(kWriteLog, false);
        QStringList data;
        QStringList formats;
        for(int i = 0; i < kDefaultDataCount; ++i){
            data.append(QString());
            formats.append(QString::fromLatin1(i == kDefaultDataCount - 1 ? kFormatFloat2 : kFormatInt));
        }
        applyRows(data, formats);
        invalidatePreview();
        emit formatTextChanged();
        emit writeLogChanged();
        notifyDataChanged();
        emit dataFormatsChanged();
    }

    int MakeTextPanelController::rowCount() const
    {
        if(tool_ == nullptr){
            return 0;
        }
        const int count = static_cast<int>(tool_->propertySize(kRowData));
        return std::clamp(count, kMinDataCount, kMaxDataCount);
    }

    QString MakeTextPanelController::rowBinding(int index) const
    {
        if(tool_ == nullptr || index < 0){
            return QString();
        }
        const std::optional<agv::String> value = tool_->propertyString(kRowData, static_cast<size_t>(index));
        return value.has_value() ? QString::fromStdString(value.value()) : QString();
    }

    QString MakeTextPanelController::rowValueText(int index) const
    {
        const QString binding = rowBinding(index);
        if(binding.isEmpty()){
            return QStringLiteral("--");
        }
        const ResolvedSource resolved = ResolveReference(tool_, binding);
        if(resolved.pin == nullptr){
            return QStringLiteral("--");
        }
        return agv::toolbox::SourcePinValueText(resolved.pin);
    }

    QString MakeTextPanelController::defaultFormatForType(const QString& type) const
    {
        if(type == QLatin1String("FLOAT")){
            return QString::fromLatin1(kFormatFloat2);
        }
        if(type == QLatin1String("STRING")){
            return QString::fromLatin1(kFormatString);
        }
        return QString::fromLatin1(kFormatInt);
    }

    void MakeTextPanelController::collectRows(QStringList* data, QStringList* formats) const
    {
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            data->append(rowBinding(i));
            const std::optional<agv::String> value = tool_->propertyString(kRowFormats, static_cast<size_t>(i));
            formats->append(QString::fromStdString(value.value_or(agv::String(kFormatInt))));
        }
    }

    bool MakeTextPanelController::applyRows(const QStringList& data, const QStringList& formats)
    {
        if(tool_ == nullptr || data.size() != formats.size()){
            return false;
        }
        const int count = data.size();
        if(count < kMinDataCount || count > kMaxDataCount){
            return false;
        }
        for(const QString& format : formats){
            if(!IsValidRowFormat(format)){
                return false;
            }
        }
        const size_t row_count = static_cast<size_t>(count);
        if(!tool_->resizeProperty(kRowIndexes, row_count) || !tool_->resizeProperty(kRowData, row_count)
            || !tool_->resizeProperty(kRowFormats, row_count)){
            return false;
        }
        for(int i = 0; i < count; ++i){
            tool_->setPropertyInt(kRowIndexes, i + 1, static_cast<size_t>(i));
        }
        agv::MultiStrings data_links;
        agv::MultiStrings row_formats;
        data_links.reserve(row_count);
        row_formats.reserve(row_count);
        for(const QString& item : data){
            data_links.push_back(item.toStdString());
        }
        for(const QString& item : formats){
            row_formats.push_back(item.toStdString());
        }
        if(!tool_->setPropertyStrings(kRowData, data_links)){
            return false;
        }
        return tool_->setPropertyStrings(kRowFormats, row_formats);
    }

    void MakeTextPanelController::refreshResult()
    {
        const agv::core::Tool* const_tool = tool_;
        const agv::core::SourcePin* text_pin = const_tool != nullptr ? const_tool->getSourcePin(kText) : nullptr;
        std::optional<agv::String> text;
        if(text_pin != nullptr){
            text = text_pin->dataBuffer().getStringValueCopy(0);
        }
        result_ok_ = text.has_value();
        result_text_ = result_ok_ ? QString::fromStdString(text.value()) : QString();
    }

    void MakeTextPanelController::invalidatePreview()
    {
        if(!has_run_){
            return;
        }
        has_run_ = false;
        result_ok_ = false;
        result_text_.clear();
        emit resultChanged();
        emit hasRunChanged();
    }

    void MakeTextPanelController::notifyDataChanged()
    {
        emit dataBindingsChanged();
        emit dataValuesChanged();
        emit sourceTreeChanged();
    }

}
