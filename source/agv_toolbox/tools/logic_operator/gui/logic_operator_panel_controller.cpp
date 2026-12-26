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
#include <optional>
#include <QDebug>
#include <QVariantMap>
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool.h"
#include "logic_operator_tool_contract.h"

namespace agv::toolbox::logic_operator {

    namespace
    {
        /// @brief 第 index 行某族输入引脚（Bool 或 Int）只读视图；工具为空或越界返回 nullptr。
        const agv::core::SinkPin* RowPin(const agv::core::Tool* tool, const char* const* pin_keys, int index)
        {
            if(tool == nullptr || index < 0 || index >= kMaxDataCount){
                return nullptr;
            }
            return tool->getSinkPin(pin_keys[index]);
        }

        bool IsBound(const agv::core::SinkPin* pin)
        {
            return pin != nullptr && pin->source() != nullptr;
        }

        QString BoundText(const agv::core::SinkPin* pin)
        {
            const agv::core::Tool* owner = pin->source()->owner();
            const QString owner_name = owner != nullptr ? QString::fromStdString(owner->nameCopy()) : QString();
            return owner_name + QLatin1Char('.') + QString::fromStdString(pin->sourceKey());
        }
    }

    LogicOperatorPanelController::LogicOperatorPanelController(agv::core::Tool* tool, QObject* parent)
        : QObject(parent), tool_(tool)
    {
    }

    QString LogicOperatorPanelController::operation() const
    {
        if(tool_ == nullptr){
            return QString::fromLatin1(kOpAnd);
        }
        return QString::fromStdString(tool_->propertyString(kOperation).value_or(agv::String(kOpAnd)));
    }

    void LogicOperatorPanelController::setOperation(const QString& value)
    {
        if(tool_ == nullptr){
            return;
        }
        const std::string operation_id = value.toStdString();
        if(operation_id == tool_->propertyString(kOperation).value_or(agv::String(kOpAnd))){
            return;
        }
        // 校验交给工具属性校验器：非法运算类型写入失败，界面保持原值。
        if(!tool_->setPropertyString(kOperation, operation_id)){
            return;
        }
        // 行数与运算类型对齐：NOT 只保留 1 行；其余至少 2 行。
        if(operation_id == kOpNot){
            trimRows(1);
        }else if(rowCount() < kMinDataCount){
            tool_->setPropertyInt(kDataCount, kMinDataCount);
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

    QVariantList LogicOperatorPanelController::inputCandidates() const
    {
        QVariantList candidates;
        if(tool_ == nullptr){
            return candidates;
        }
        const agv::core::Process* process = tool_->hostProcess();
        if(process == nullptr){
            return candidates;
        }
        // 候选只列同过程其它工具的非 Status 输出：Bool 判定结果推荐，Int 状态/数值谨慎引用。
        const std::vector<agv::core::Tool*> siblings = process->toolSnapshot();
        for(agv::core::Tool* sibling : siblings){
            if(sibling == nullptr || sibling == tool_){
                continue;
            }
            const agv::core::Tool* const_sibling = sibling;
            for(const auto& pin : const_sibling->pinMetadata()){
                if(pin.direction != agv::core::PinDirection::kOut || pin.key == agv::core::Tool::kStatusPinKey){
                    continue;
                }
                if(pin.data_type != agv::core::DataType::kBool && pin.data_type != agv::core::DataType::kInt){
                    continue;
                }
                const bool is_bool = pin.data_type == agv::core::DataType::kBool;
                QString value_text = QStringLiteral("--");
                const agv::core::SourcePin* source = const_sibling->getSourcePin(pin.key);
                if(source != nullptr){
                    if(is_bool){
                        const std::optional<bool> bool_value = source->dataBuffer().getBoolValue(0);
                        if(bool_value.has_value()){
                            value_text = bool_value.value() ? QStringLiteral("1") : QStringLiteral("0");
                        }
                    }else{
                        const std::optional<int> int_value = source->dataBuffer().getIntValue(0);
                        if(int_value.has_value()){
                            value_text = QString::number(int_value.value());
                        }
                    }
                }
                QVariantMap entry;
                entry.insert(QStringLiteral("key"), QString::fromStdString(const_sibling->nameCopy()) + QLatin1Char('.') + QString::fromStdString(pin.key));
                entry.insert(QStringLiteral("type"), is_bool ? QStringLiteral("BOOL") : QStringLiteral("INT"));
                entry.insert(QStringLiteral("recommended"), is_bool);
                entry.insert(QStringLiteral("value"), value_text);
                candidates.append(entry);
            }
        }
        return candidates;
    }

    bool LogicOperatorPanelController::continuous() const
    {
        return tool_ != nullptr && tool_->propertyBool(kContinuous).value_or(false);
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
        if(tool_ == nullptr || index < 0 || index >= rowCount()){
            return;
        }
        if(key.isEmpty()){
            clearRow(index);
            invalidatePreview();
            notifyDataChanged();
            return;
        }
        // 候选格式为 "工具名.引脚名"：工具名可含点，取最后一个点分隔。
        const int split = key.lastIndexOf(QLatin1Char('.'));
        if(split <= 0 || split + 1 >= key.size()){
            qWarning("Logic tool panel: invalid candidate %s", qPrintable(key));
            return;
        }
        const QString owner_name = key.left(split);
        const QString pin_key = key.mid(split + 1);
        agv::core::Process* process = tool_->hostProcess();
        if(process == nullptr){
            qWarning("Logic tool panel: tool is not attached to a process");
            return;
        }
        agv::core::Tool* owner = process->findTool(owner_name.toStdString(), false);
        if(owner == nullptr || owner == tool_){
            qWarning("Logic tool panel: no sibling tool named %s", qPrintable(owner_name));
            return;
        }
        const agv::core::Tool* const_owner = owner;
        const agv::core::SourcePin* source_pin = const_owner->getSourcePin(pin_key.toStdString());
        if(source_pin == nullptr){
            qWarning("Logic tool panel: no output pin %s on tool %s", qPrintable(pin_key), qPrintable(owner_name));
            return;
        }
        const agv::core::DataType data_type = source_pin->spec().data_type;
        if(data_type != agv::core::DataType::kBool && data_type != agv::core::DataType::kInt){
            qWarning("Logic tool panel: %s is neither a bool nor an int output", qPrintable(key));
            return;
        }
        const bool is_bool = data_type == agv::core::DataType::kBool;
        const agv::core::PinKey target_key = is_bool ? kDataPinKeys[index] : kValuePinKeys[index];
        const agv::core::PinKey other_key = is_bool ? kValuePinKeys[index] : kDataPinKeys[index];
        // 先连新引脚、成功后再断开另一族：连接被拒绝时原有绑定保持不动。
        if(!tool_->connect(target_key, const_cast<agv::core::SourcePin*>(source_pin))){
            return;
        }
        tool_->connect(other_key, nullptr);
        invalidatePreview();
        notifyDataChanged();
    }

    void LogicOperatorPanelController::addData()
    {
        if(tool_ == nullptr || operation() == QLatin1String(kOpNot)){
            return;
        }
        const int count = rowCount();
        if(count >= kMaxDataCount){
            return;
        }
        if(tool_->setPropertyInt(kDataCount, count + 1)){
            invalidatePreview();
            notifyDataChanged();
        }
    }

    void LogicOperatorPanelController::removeData(int index)
    {
        if(tool_ == nullptr){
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
        if(tool_->setPropertyInt(kDataCount, count - 1)){
            invalidatePreview();
            notifyDataChanged();
        }
    }

    void LogicOperatorPanelController::runOnce()
    {
        if(tool_ == nullptr){
            return;
        }
        // 试运行直接走逻辑插件的真实实现，结果从输出引脚回读，避免面板另写一套算法。
        const bool ran = tool_->run();
        if(!ran){
            qWarning("Logic tool panel: tool run() returned false, tool iid=%s", tool_->iid().c_str());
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
        emit inputCandidatesChanged();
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
        if(tool_ == nullptr){
            return;
        }
        for(int i = 0; i < kMaxDataCount; ++i){
            clearRow(i);
        }
        tool_->setPropertyString(kOperation, kOpAnd);
        tool_->setPropertyInt(kDataCount, kDefaultDataCount);
        tool_->setPropertyBool(kContinuous, false);
        invalidatePreview();
        emit operationChanged();
        emit continuousChanged();
        notifyDataChanged();
    }

    void LogicOperatorPanelController::setContinuous(bool value)
    {
        if(tool_ == nullptr || continuous() == value){
            return;
        }
        if(tool_->setPropertyBool(kContinuous, value)){
            emit continuousChanged();
        }
    }

    int LogicOperatorPanelController::rowCount() const
    {
        if(tool_ == nullptr){
            return 0;
        }
        const int count = tool_->propertyInt(kDataCount).value_or(kDefaultDataCount);
        return std::clamp(count, 1, kMaxDataCount);
    }

    QString LogicOperatorPanelController::rowBinding(int index) const
    {
        const agv::core::SinkPin* bool_pin = RowPin(tool_, kDataPinKeys, index);
        const agv::core::SinkPin* int_pin = RowPin(tool_, kValuePinKeys, index);
        if(IsBound(bool_pin)){
            return BoundText(bool_pin);
        }
        if(IsBound(int_pin)){
            return BoundText(int_pin);
        }
        return QString();
    }

    QString LogicOperatorPanelController::rowValueText(int index) const
    {
        const agv::core::SinkPin* bool_pin = RowPin(tool_, kDataPinKeys, index);
        if(IsBound(bool_pin)){
            const std::optional<bool> bool_value = bool_pin->dataBuffer().getBoolValue(0);
            if(!bool_value.has_value()){
                return QStringLiteral("--");
            }
            return bool_value.value() ? QStringLiteral("1") : QStringLiteral("0");
        }
        const agv::core::SinkPin* int_pin = RowPin(tool_, kValuePinKeys, index);
        if(IsBound(int_pin)){
            const std::optional<int> int_value = int_pin->dataBuffer().getIntValue(0);
            return int_value.has_value() ? QString::number(int_value.value()) : QStringLiteral("--");
        }
        return QStringLiteral("--");
    }

    void LogicOperatorPanelController::clearRow(int index)
    {
        if(tool_ == nullptr || index < 0 || index >= kMaxDataCount){
            return;
        }
        tool_->connect(kDataPinKeys[index], nullptr);
        tool_->connect(kValuePinKeys[index], nullptr);
    }

    void LogicOperatorPanelController::moveRowBinding(int from, int to)
    {
        if(tool_ == nullptr || from < 0 || to < 0 || from >= kMaxDataCount || to >= kMaxDataCount || from == to){
            return;
        }
        const agv::core::Tool* tool = constToolView();
        const agv::core::SinkPin* bool_pin = tool->getSinkPin(kDataPinKeys[from]);
        agv::core::SourcePin* bool_source = bool_pin != nullptr ? bool_pin->source() : nullptr;
        const agv::core::SinkPin* int_pin = tool->getSinkPin(kValuePinKeys[from]);
        agv::core::SourcePin* int_source = int_pin != nullptr ? int_pin->source() : nullptr;
        tool_->connect(kDataPinKeys[to], bool_source);
        tool_->connect(kValuePinKeys[to], int_source);
    }

    void LogicOperatorPanelController::trimRows(int target_count)
    {
        if(tool_ == nullptr){
            return;
        }
        const int current = rowCount();
        const int clamped = std::clamp(target_count, 1, kMaxDataCount);
        if(!tool_->setPropertyInt(kDataCount, clamped)){
            return;
        }
        for(int i = clamped; i < current; ++i){
            clearRow(i);
        }
    }

    void LogicOperatorPanelController::refreshResult()
    {
        const agv::core::Tool* tool = constToolView();
        const agv::core::SourcePin* result_pin = tool != nullptr ? tool->getSourcePin(kResult) : nullptr;
        const std::optional<bool> result_value = result_pin != nullptr ? result_pin->dataBuffer().getBoolValue(0) : std::nullopt;
        result_ok_ = result_value.value_or(false);
        result_bool_ = result_ok_ ? 1 : 0;
        const agv::core::SourcePin* status_pin = tool != nullptr ? tool->getSourcePin(kModuleStatus) : nullptr;
        const std::optional<int> status_value = status_pin != nullptr ? status_pin->dataBuffer().getIntValue(0) : std::nullopt;
        module_status_ = status_value.value_or(0);
        const agv::core::SourcePin* string_pin = tool != nullptr ? tool->getSourcePin(kResultString) : nullptr;
        const agv::String text = string_pin != nullptr ? string_pin->dataBuffer().getStringValueCopy(0).value_or(agv::String()) : agv::String();
        result_string_ = QString::fromStdString(text);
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
        emit inputCandidatesChanged();
    }

}
