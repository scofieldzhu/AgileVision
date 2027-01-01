/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_panel_controller.cpp
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#include "logic_operator_panel_controller.h"
#include <algorithm>
#include <QDebug>
#include <QVariantMap>
#include "logic_operator_tool_contract.h"
#include "agv_uikit/source_pin_tree.h"
#include "tool_view_model.h"

namespace agv::toolbox::logic_operator {

    namespace
    {
        agv::uikit::SourcePinTypeFilter LogicSourceFilter()
        {
            agv::uikit::SourcePinTypeFilter filter;
            filter.allow_bool = true;
            filter.allow_int = true;
            filter.allow_float = false;
            filter.allow_string = false;
            return filter;
        }

        /// @brief 第 index 行某族输入引脚（Bool 或 Int）的绑定来源引用；未绑定或越界返回空串。
        QString RowSourceReference(const agv::toolbox::ToolViewModel* view_model, const char* const* pin_keys, int index)
        {
            if(view_model == nullptr || index < 0 || index >= kMaxDataCount){
                return QString();
            }
            return view_model->sinkSourceReference(QString::fromLatin1(pin_keys[index]));
        }

        /// @brief 第 index 行某族输入引脚是否已绑定上游。
        bool IsRowBound(const agv::toolbox::ToolViewModel* view_model, const char* const* pin_keys, int index)
        {
            if(view_model == nullptr || index < 0 || index >= kMaxDataCount){
                return false;
            }
            return view_model->isSourceConnected(QString::fromLatin1(pin_keys[index]));
        }
    }

    LogicOperatorPanelController::LogicOperatorPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent)
        : QObject(parent), view_model_(view_model)
    {
        if(view_model_ != nullptr){
            view_model_->setParent(this);
        }
    }

    QString LogicOperatorPanelController::toolName() const
    {
        return view_model_ != nullptr ? view_model_->toolName() : QString();
    }

    void LogicOperatorPanelController::setToolName(const QString& value)
    {
        if(view_model_ != nullptr){
            view_model_->setToolName(value);
        }
        // 无论接受与否都通知界面回读真值，避免输入框与工具实例名脱节。
        emit toolNameChanged();
    }

    QString LogicOperatorPanelController::operation() const
    {
        if(view_model_ == nullptr){
            return QString::fromLatin1(kOpAnd);
        }
        const QVariant value = view_model_->propertyValue(kOperation);
        if(!value.isValid() || value.toString().isEmpty()){
            return QString::fromLatin1(kOpAnd);
        }
        return value.toString();
    }

    void LogicOperatorPanelController::setOperation(const QString& value)
    {
        if(view_model_ == nullptr){
            return;
        }
        if(value == operation()){
            return;
        }
        // 校验交给工具属性校验器：非法运算类型写入失败，界面保持原值。
        if(!view_model_->setPropertyValue(kOperation, value)){
            return;
        }
        // 行数与运算类型对齐：NOT 只保留 1 行；其余至少 2 行。
        if(value == QLatin1String(kOpNot)){
            trimRows(1);
        }else if(rowCount() < kMinDataCount){
            view_model_->setPropertyValue(kDataCount, kMinDataCount);
        }
        invalidatePreview();
        emit operationChanged();
        notifyDataChanged();
    }

    QStringList LogicOperatorPanelController::dataBindings() const
    {
        QStringList bindings;
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            bindings.append(rowBinding(i));
        }
        return bindings;
    }

    QVariantList LogicOperatorPanelController::inputValues() const
    {
        QVariantList values;
        const int count = rowCount();
        for(int i = 0; i < count; ++i){
            values.append(rowValueText(i));
        }
        return values;
    }

    QVariantList LogicOperatorPanelController::sourceTree() const
    {
        // 数据源树由纯 UI 层构建：ViewModel 先把领域工具投影为快照，再按 Bool/Int 过滤。
        if(view_model_ == nullptr){
            return QVariantList();
        }
        const agv::uikit::SourcePinTreeSnapshot snapshot = view_model_->captureSourceTree();
        QVariantList tree = agv::uikit::BuildSourcePinTree(snapshot, LogicSourceFilter());
        // 在叶子节点上标注推荐语义：Bool 判定结果推荐，Int 状态/数值谨慎引用。
        for(QVariant& root_variant : tree){
            QVariantMap root_node = root_variant.toMap();
            QVariantList tool_nodes = root_node.value(QStringLiteral("children")).toList();
            for(QVariant& tool_variant : tool_nodes){
                QVariantMap tool_node = tool_variant.toMap();
                QVariantList pin_nodes = tool_node.value(QStringLiteral("children")).toList();
                for(QVariant& pin_variant : pin_nodes){
                    QVariantMap pin_node = pin_variant.toMap();
                    const bool recommended = pin_node.value(QStringLiteral("type")).toString() == QLatin1String("BOOL");
                    pin_node.insert(QStringLiteral("badge"), recommended ? tr("Recommended") : tr("Caution"));
                    pin_node.insert(QStringLiteral("tone"), recommended ? QStringLiteral("brand") : QStringLiteral("warning"));
                    pin_variant = pin_node;
                }
                tool_node.insert(QStringLiteral("children"), pin_nodes);
                tool_variant = tool_node;
            }
            root_node.insert(QStringLiteral("children"), tool_nodes);
            root_variant = root_node;
        }
        return tree;
    }

    void LogicOperatorPanelController::refreshSourceTree()
    {
        emit sourceTreeChanged();
        emit inputValuesChanged();
    }

    bool LogicOperatorPanelController::continuous() const
    {
        return view_model_ != nullptr && view_model_->propertyValue(kContinuous).toBool();
    }

    bool LogicOperatorPanelController::hasRun() const
    {
        return has_run_;
    }

    bool LogicOperatorPanelController::resultOk() const
    {
        return result_ok_;
    }

    int LogicOperatorPanelController::moduleStatus() const
    {
        return module_status_;
    }

    int LogicOperatorPanelController::resultBool() const
    {
        return result_bool_;
    }

    QString LogicOperatorPanelController::resultString() const
    {
        return result_string_;
    }

    void LogicOperatorPanelController::bindData(int index, const QString& key)
    {
        if(view_model_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(key.isEmpty()){
            clearRow(index);
            invalidatePreview();
            notifyDataChanged();
            return;
        }
        // 候选格式为 "工具名.引脚名"：由 ViewModel 校验解析并判定 Bool/Int 类型。
        agv::toolbox::ToolSourcePinRef resolved;
        if(!view_model_->resolveSourcePin(key, LogicSourceFilter(), &resolved)){
            qWarning("Logic tool panel: cannot resolve bool/int output %s", qPrintable(key));
            return;
        }
        const bool is_bool = resolved.type == agv::uikit::SourcePinValueType::kBool;
        const QString target_key = QString::fromLatin1(is_bool ? kDataPinKeys[index] : kValuePinKeys[index]);
        const QString other_key = QString::fromLatin1(is_bool ? kValuePinKeys[index] : kDataPinKeys[index]);
        // 先连新引脚、成功后再断开另一族：连接被拒绝时原有绑定保持不动。
        if(!view_model_->connectSource(target_key, key)){
            return;
        }
        view_model_->disconnectSource(other_key);
        invalidatePreview();
        notifyDataChanged();
    }

    void LogicOperatorPanelController::addData()
    {
        if(view_model_ == nullptr || operation() == QLatin1String(kOpNot)){
            return;
        }
        const int count = rowCount();
        if(count >= kMaxDataCount){
            return;
        }
        if(view_model_->setPropertyValue(kDataCount, count + 1)){
            invalidatePreview();
            notifyDataChanged();
        }
    }

    void LogicOperatorPanelController::removeData(int index)
    {
        if(view_model_ == nullptr){
            return;
        }
        const int count = rowCount();
        const int min_count = operation() == QLatin1String(kOpNot) ? 1 : kMinDataCount;
        if(count <= min_count || index < 0 || index >= count){
            return;
        }
        // 后续行依次前移：逐行搬运两族绑定，最后清空尾行，保持「前 N 行有效」不变式。
        for(int i = index; i + 1 < count; ++i){
            moveRowBinding(i + 1, i);
        }
        clearRow(count - 1);
        if(view_model_->setPropertyValue(kDataCount, count - 1)){
            invalidatePreview();
            notifyDataChanged();
        }
    }

    void LogicOperatorPanelController::runOnce()
    {
        if(view_model_ == nullptr){
            return;
        }
        // 试运行直接走逻辑插件的真实实现，结果从输出引脚回读，避免面板另写一套算法。
        const bool ran = view_model_->run();
        if(!ran){
            qWarning("Logic tool panel: tool run() returned false, tool iid=%s", qPrintable(view_model_->toolIid()));
            has_run_ = false;
            result_ok_ = false;
            module_status_ = 0;
            result_bool_ = 0;
            result_string_.clear();
        }else{
            refreshResult();
            has_run_ = true;
        }
        emit resultChanged();
        emit hasRunChanged();
        emit inputValuesChanged();
        emit sourceTreeChanged();
    }

    void LogicOperatorPanelController::confirm()
    {
        runOnce();
    }

    void LogicOperatorPanelController::cancel()
    {
        setContinuous(false);
        invalidatePreview();
    }

    void LogicOperatorPanelController::reset()
    {
        if(view_model_ == nullptr){
            return;
        }
        for(int i = 0; i < kMaxDataCount; ++i){
            clearRow(i);
        }
        view_model_->setPropertyValue(kOperation, QString::fromLatin1(kOpAnd));
        view_model_->setPropertyValue(kDataCount, kDefaultDataCount);
        view_model_->setPropertyValue(kContinuous, false);
        invalidatePreview();
        emit operationChanged();
        emit continuousChanged();
        notifyDataChanged();
    }

    void LogicOperatorPanelController::setContinuous(bool value)
    {
        if(view_model_ == nullptr || continuous() == value){
            return;
        }
        if(view_model_->setPropertyValue(kContinuous, value)){
            emit continuousChanged();
        }
    }

    int LogicOperatorPanelController::rowCount() const
    {
        if(view_model_ == nullptr){
            return 0;
        }
        const QVariant value = view_model_->propertyValue(kDataCount);
        const int count = value.isValid() ? value.toInt() : kDefaultDataCount;
        return std::clamp(count, 1, kMaxDataCount);
    }

    QString LogicOperatorPanelController::rowBinding(int index) const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        if(IsRowBound(view_model_, kDataPinKeys, index)){
            return RowSourceReference(view_model_, kDataPinKeys, index);
        }
        if(IsRowBound(view_model_, kValuePinKeys, index)){
            return RowSourceReference(view_model_, kValuePinKeys, index);
        }
        return QString();
    }

    QString LogicOperatorPanelController::rowValueText(int index) const
    {
        if(view_model_ == nullptr){
            return agv::uikit::SourcePinEmptyValueText();
        }
        if(IsRowBound(view_model_, kDataPinKeys, index)){
            const QVariant value = view_model_->sinkPinValue(QString::fromLatin1(kDataPinKeys[index]));
            if(!value.isValid()){
                return agv::uikit::SourcePinEmptyValueText();
            }
            return value.toBool() ? QStringLiteral("1") : QStringLiteral("0");
        }
        if(IsRowBound(view_model_, kValuePinKeys, index)){
            const QVariant value = view_model_->sinkPinValue(QString::fromLatin1(kValuePinKeys[index]));
            return value.isValid() ? QString::number(value.toInt()) : agv::uikit::SourcePinEmptyValueText();
        }
        return agv::uikit::SourcePinEmptyValueText();
    }

    void LogicOperatorPanelController::clearRow(int index)
    {
        if(view_model_ == nullptr || index < 0 || index >= kMaxDataCount){
            return;
        }
        view_model_->disconnectSource(QString::fromLatin1(kDataPinKeys[index]));
        view_model_->disconnectSource(QString::fromLatin1(kValuePinKeys[index]));
    }

    void LogicOperatorPanelController::moveRowBinding(int from, int to)
    {
        if(view_model_ == nullptr || from < 0 || to < 0 || from >= kMaxDataCount || to >= kMaxDataCount || from == to){
            return;
        }
        const QString bool_reference = view_model_->sinkSourceReference(QString::fromLatin1(kDataPinKeys[from]));
        const QString int_reference = view_model_->sinkSourceReference(QString::fromLatin1(kValuePinKeys[from]));
        const QString bool_target = QString::fromLatin1(kDataPinKeys[to]);
        const QString int_target = QString::fromLatin1(kValuePinKeys[to]);
        if(bool_reference.isEmpty()){
            view_model_->disconnectSource(bool_target);
        }else{
            view_model_->connectSource(bool_target, bool_reference);
        }
        if(int_reference.isEmpty()){
            view_model_->disconnectSource(int_target);
        }else{
            view_model_->connectSource(int_target, int_reference);
        }
    }

    void LogicOperatorPanelController::trimRows(int target_count)
    {
        if(view_model_ == nullptr){
            return;
        }
        const int current = rowCount();
        const int clamped = std::clamp(target_count, 1, kMaxDataCount);
        if(!view_model_->setPropertyValue(kDataCount, clamped)){
            return;
        }
        for(int i = clamped; i < current; ++i){
            clearRow(i);
        }
    }

    void LogicOperatorPanelController::refreshResult()
    {
        result_ok_ = view_model_ != nullptr && view_model_->sourcePinValue(QString::fromLatin1(kResult)).toBool();
        result_bool_ = result_ok_ ? 1 : 0;
        module_status_ = view_model_ != nullptr ? view_model_->sourcePinValue(QString::fromLatin1(kModuleStatus)).toInt() : 0;
        result_string_ = view_model_ != nullptr ? view_model_->sourcePinValue(QString::fromLatin1(kResultString)).toString() : QString();
    }

    void LogicOperatorPanelController::invalidatePreview()
    {
        // 结果区很醒目：运算类型/订阅一变，旧结果不再代表当前配置，必须退回「未运行」。
        if(!has_run_){
            return;
        }
        has_run_ = false;
        result_ok_ = false;
        module_status_ = 0;
        result_bool_ = 0;
        result_string_.clear();
        emit resultChanged();
        emit hasRunChanged();
    }

    void LogicOperatorPanelController::notifyDataChanged()
    {
        emit dataBindingsChanged();
        emit inputValuesChanged();
        emit sourceTreeChanged();
    }

}
