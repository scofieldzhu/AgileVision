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
#include "make_text_tool_contract.h"
#include "agv_uikit/source_pin_tree.h"
#include "tool_view_model.h"
#include <algorithm>
#include <QDebug>
#include <QVariantMap>

namespace agv::toolbox::make_text {

    namespace
    {
        const char* const kFamilyTypes[] = {"BOOL", "INT", "FLOAT", "STRING"};

        int FamilyIndexOf(agv::uikit::SourcePinValueType type)
        {
            switch(type){
                case agv::uikit::SourcePinValueType::kBool: return 0;
                case agv::uikit::SourcePinValueType::kInt: return 1;
                case agv::uikit::SourcePinValueType::kFloat: return 2;
                case agv::uikit::SourcePinValueType::kString: return 3;
                default: return -1;
            }
        }

        /// @brief 把上游引脚的当前值格式化为面板展示文本；无值显示 "--"。
        QString FormatPinValue(const QVariant& value)
        {
            if(!value.isValid()){
                return agv::uikit::SourcePinEmptyValueText();
            }
            switch(value.typeId()){
                case QMetaType::Bool: return value.toBool() ? QStringLiteral("1") : QStringLiteral("0");
                case QMetaType::Int: return QString::number(value.toInt());
                case QMetaType::Double: return QString::number(value.toDouble(), 'g', 6);
                case QMetaType::QString: return value.toString();
                default: return agv::uikit::SourcePinEmptyValueText();
            }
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

    MakeTextPanelController::MakeTextPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent)
        : QObject(parent), view_model_(view_model)
    {
        if(view_model_ != nullptr){
            view_model_->setParent(this);
        }
    }

    QString MakeTextPanelController::toolName() const
    {
        return view_model_ != nullptr ? view_model_->toolName() : QString();
    }

    void MakeTextPanelController::setToolName(const QString& value)
    {
        if(view_model_ != nullptr){
            view_model_->setToolName(value);
        }
        // 无论接受与否都通知界面回读真值，避免输入框与工具实例名脱节。
        emit toolNameChanged();
    }

    QString MakeTextPanelController::formatText() const
    {
        if(view_model_ == nullptr){
            return QString::fromLatin1(kDefaultFormatText);
        }
        const QVariant value = view_model_->propertyValue(kFormatText);
        return value.isValid() ? value.toString() : QString::fromLatin1(kDefaultFormatText);
    }

    void MakeTextPanelController::setFormatText(const QString& value)
    {
        if(view_model_ == nullptr || formatText() == value){
            return;
        }
        if(!view_model_->setPropertyValue(kFormatText, value)){
            qWarning("MakeText tool panel: cannot update FormatText while tool is running, tool iid=%s",
                qPrintable(view_model_->toolIid()));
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
            const QVariant value = view_model_->propertyValue(kRowFormats, i);
            formats.append(value.isValid() ? value.toString() : QString::fromLatin1(kFormatInt));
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
        // 数据源树由纯 UI 层构建：ViewModel 先把领域工具投影为快照，再按四类标量类型过滤。
        if(view_model_ == nullptr){
            return QVariantList();
        }
        return agv::uikit::BuildSourcePinTree(view_model_->captureSourceTree(), agv::uikit::SourcePinTypeFilter{});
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
        return view_model_ != nullptr && view_model_->propertyValue(kWriteLog).toBool();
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
        if(view_model_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(key.isEmpty()){
            if(view_model_->setPropertyValue(kRowData, QString(), index)){
                invalidatePreview();
                notifyDataChanged();
            }
            return;
        }
        agv::toolbox::ToolSourcePinRef resolved;
        if(!view_model_->resolveSourcePin(key, agv::uikit::SourcePinTypeFilter{}, &resolved)){
            qWarning("MakeText tool panel: cannot resolve upstream output %s", qPrintable(key));
            return;
        }
        const int family = FamilyIndexOf(resolved.type);
        if(family < 0){
            qWarning("MakeText tool panel: unsupported upstream output type %s", qPrintable(key));
            return;
        }
        if(!view_model_->setPropertyValue(kRowData, key, index)){
            return;
        }
        const QString type = QString::fromLatin1(kFamilyTypes[family]);
        view_model_->setPropertyValue(kRowFormats, defaultFormatForType(type), index);
        invalidatePreview();
        notifyDataChanged();
        emit dataFormatsChanged();
    }

    void MakeTextPanelController::setDataFormat(int index, const QString& format)
    {
        if(view_model_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(!IsValidRowFormat(format)){
            qWarning("MakeText tool panel: unsupported row format %s", qPrintable(format));
            return;
        }
        if(view_model_->setPropertyValue(kRowFormats, format, index)){
            invalidatePreview();
            emit dataFormatsChanged();
        }
    }

    void MakeTextPanelController::addData()
    {
        if(view_model_ == nullptr || rowCount() >= kMaxDataCount){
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
        if(view_model_ == nullptr || count <= kMinDataCount || index < 0 || index >= count){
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
        if(view_model_ == nullptr || index <= 0 || index >= rowCount()){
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
        if(view_model_ == nullptr || index < 0 || index + 1 >= count){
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
        if(view_model_ == nullptr || writeLog() == value){
            return;
        }
        if(view_model_->setPropertyValue(kWriteLog, value)){
            emit writeLogChanged();
        }
    }

    void MakeTextPanelController::runOnce()
    {
        if(view_model_ == nullptr){
            return;
        }
        // 试运行直接走逻辑插件的真实实现，结果从输出引脚回读，避免面板另写一套算法。
        const bool ran = view_model_->run();
        if(!ran){
            qWarning("MakeText tool panel: tool run() returned false, tool iid=%s", qPrintable(view_model_->toolIid()));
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
        if(view_model_ == nullptr){
            return;
        }
        view_model_->setPropertyValue(kFormatText, QString::fromLatin1(kDefaultFormatText));
        view_model_->setPropertyValue(kWriteLog, false);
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
        if(view_model_ == nullptr){
            return 0;
        }
        const int count = view_model_->propertySize(kRowData);
        return std::clamp(count, kMinDataCount, kMaxDataCount);
    }

    QString MakeTextPanelController::rowBinding(int index) const
    {
        if(view_model_ == nullptr || index < 0){
            return QString();
        }
        const QVariant value = view_model_->propertyValue(kRowData, index);
        return value.isValid() ? value.toString() : QString();
    }

    QString MakeTextPanelController::rowValueText(int index) const
    {
        const QString binding = rowBinding(index);
        if(binding.isEmpty()){
            return agv::uikit::SourcePinEmptyValueText();
        }
        agv::toolbox::ToolSourcePinRef resolved;
        if(view_model_ == nullptr || !view_model_->resolveSourcePin(binding, agv::uikit::SourcePinTypeFilter{}, &resolved)){
            return agv::uikit::SourcePinEmptyValueText();
        }
        return FormatPinValue(resolved.value);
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
            const QVariant value = view_model_->propertyValue(kRowFormats, i);
            formats->append(value.isValid() ? value.toString() : QString::fromLatin1(kFormatInt));
        }
    }

    bool MakeTextPanelController::applyRows(const QStringList& data, const QStringList& formats)
    {
        if(view_model_ == nullptr || data.size() != formats.size()){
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
        if(!view_model_->resizeProperty(kRowIndexes, count) || !view_model_->resizeProperty(kRowData, count)
            || !view_model_->resizeProperty(kRowFormats, count)){
            return false;
        }
        for(int i = 0; i < count; ++i){
            view_model_->setPropertyValue(kRowIndexes, i + 1, i);
        }
        if(!view_model_->setPropertyValue(kRowData, data)){
            return false;
        }
        return view_model_->setPropertyValue(kRowFormats, formats);
    }

    void MakeTextPanelController::refreshResult()
    {
        const QVariant text = view_model_ != nullptr ? view_model_->sourcePinValue(kText) : QVariant();
        result_ok_ = text.isValid();
        result_text_ = result_ok_ ? text.toString() : QString();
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
