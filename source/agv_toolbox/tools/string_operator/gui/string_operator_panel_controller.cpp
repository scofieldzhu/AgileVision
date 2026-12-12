/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_panel_controller.cpp
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */
#include "string_operator_panel_controller.h"
#include <optional>
#include <QDebug>
#include "string_operator_tool_contract.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool.h"

namespace agv::toolbox::string_operator {

    namespace
    {
        QString ToQString(const agv::String& value)
        {
            return QString::fromStdString(value);
        }
    }

    StringOperatorPanelController::StringOperatorPanelController(agv::core::Tool* tool, QObject* parent)
        : QObject(parent), tool_(tool)
    {
    }

    QString StringOperatorPanelController::operation() const
    {
        if(tool_ == nullptr){
            return QString::fromLatin1(kOpTrim);
        }
        return ToQString(tool_->propertyString(kOperation).value_or(agv::String(kOpTrim)));
    }

    void StringOperatorPanelController::setOperation(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kOperation, value.toStdString())){
            invalidatePreview();
            emit operationChanged();
        }
    }

    QString StringOperatorPanelController::manualInput() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return ToQString(tool_->propertyString(kManualInput).value_or(agv::String()));
    }

    void StringOperatorPanelController::setManualInput(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kManualInput, value.toStdString())){
            invalidatePreview();
            emit manualInputChanged();
            emit inputTextChanged();
        }
    }

    bool StringOperatorPanelController::useUpstream() const
    {
        return tool_ != nullptr && tool_->propertyBool(kUseUpstream).value_or(false);
    }

    void StringOperatorPanelController::setUseUpstream(bool value)
    {
        if(tool_ != nullptr && tool_->setPropertyBool(kUseUpstream, value)){
            invalidatePreview();
            emit useUpstreamChanged();
            emit inputTextChanged();
        }
    }

    int StringOperatorPanelController::startIndex() const
    {
        return tool_ != nullptr ? tool_->propertyInt(kStartIndex).value_or(0) : 0;
    }

    void StringOperatorPanelController::setStartIndex(int value)
    {
        if(tool_ != nullptr && tool_->setPropertyInt(kStartIndex, value)){
            invalidatePreview();
            emit startIndexChanged();
        }
    }

    int StringOperatorPanelController::length() const
    {
        return tool_ != nullptr ? tool_->propertyInt(kLength).value_or(0) : 0;
    }

    void StringOperatorPanelController::setLength(int value)
    {
        if(tool_ != nullptr && tool_->setPropertyInt(kLength, value)){
            invalidatePreview();
            emit lengthChanged();
        }
    }

    QString StringOperatorPanelController::delimiter() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return ToQString(tool_->propertyString(kDelimiter).value_or(agv::String()));
    }

    void StringOperatorPanelController::setDelimiter(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kDelimiter, value.toStdString())){
            invalidatePreview();
            emit delimiterChanged();
        }
    }

    int StringOperatorPanelController::segmentIndex() const
    {
        return tool_ != nullptr ? tool_->propertyInt(kSegmentIndex).value_or(1) : 1;
    }

    void StringOperatorPanelController::setSegmentIndex(int value)
    {
        if(tool_ != nullptr && tool_->setPropertyInt(kSegmentIndex, value)){
            invalidatePreview();
            emit segmentIndexChanged();
        }
    }

    QString StringOperatorPanelController::findText() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return ToQString(tool_->propertyString(kFindText).value_or(agv::String()));
    }

    void StringOperatorPanelController::setFindText(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kFindText, value.toStdString())){
            invalidatePreview();
            emit findTextChanged();
        }
    }

    QString StringOperatorPanelController::replaceText() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return ToQString(tool_->propertyString(kReplaceText).value_or(agv::String()));
    }

    void StringOperatorPanelController::setReplaceText(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kReplaceText, value.toStdString())){
            invalidatePreview();
            emit replaceTextChanged();
        }
    }

    QString StringOperatorPanelController::appendText() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return ToQString(tool_->propertyString(kAppendText).value_or(agv::String()));
    }

    void StringOperatorPanelController::setAppendText(const QString& value)
    {
        if(tool_ != nullptr && tool_->setPropertyString(kAppendText, value.toStdString())){
            invalidatePreview();
            emit appendTextChanged();
        }
    }

    int StringOperatorPanelController::caseTarget() const
    {
        return tool_ != nullptr ? tool_->propertyInt(kCaseTarget).value_or(kCaseUpper) : kCaseUpper;
    }

    void StringOperatorPanelController::setCaseTarget(int value)
    {
        if(tool_ != nullptr && tool_->setPropertyInt(kCaseTarget, value)){
            invalidatePreview();
            emit caseTargetChanged();
        }
    }

    QString StringOperatorPanelController::inputText() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        if(!tool_->propertyBool(kUseUpstream).value_or(false)){
            return ToQString(tool_->propertyString(kManualInput).value_or(agv::String()));
        }
        const agv::core::SinkPin* input_pin = constToolView()->getSinkPin(kInputString);
        if(input_pin == nullptr || input_pin->source() == nullptr){
            return QString();
        }
        const char* value = input_pin->dataBuffer().getStringValue();
        return value != nullptr ? QString::fromUtf8(value) : QString();
    }

    QString StringOperatorPanelController::upstreamSource() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        const agv::core::SinkPin* input_pin = constToolView()->getSinkPin(kInputString);
        if(input_pin == nullptr || input_pin->source() == nullptr){
            return QString();
        }
        const agv::core::Tool* owner = input_pin->source()->desc().owner;
        const QString owner_name = owner != nullptr ? ToQString(owner->name()) : QString();
        return owner_name + QLatin1Char('.') + ToQString(input_pin->sourceKey());
    }

    bool StringOperatorPanelController::upstreamBound() const
    {
        if(tool_ == nullptr){
            return false;
        }
        const agv::core::SinkPin* input_pin = constToolView()->getSinkPin(kInputString);
        return input_pin != nullptr && input_pin->source() != nullptr;
    }

    QVariantList StringOperatorPanelController::upstreamCandidates() const
    {
        QVariantList candidates;
        if(tool_ == nullptr){
            return candidates;
        }
        const agv::core::Process* process = tool_->hostProcess();
        if(process == nullptr){
            return candidates;
        }
        for(auto it = process->begin(); it != process->end(); ++it){
            const agv::core::Tool* sibling = it->get();
            if(sibling == nullptr || sibling == tool_){
                continue;
            }
            for(const auto& pin : sibling->pinMetadata()){
                if(pin.direction != agv::core::PinDirection::kOut || pin.data_type != agv::core::DataType::kString){
                    continue;
                }
                candidates.append(ToQString(sibling->name()) + QLatin1Char('.') + ToQString(pin.key));
            }
        }
        return candidates;
    }

    QString StringOperatorPanelController::result() const
    {
        return result_;
    }

    bool StringOperatorPanelController::success() const
    {
        return success_;
    }

    QString StringOperatorPanelController::errorMessage() const
    {
        return error_message_;
    }

    bool StringOperatorPanelController::hasRun() const
    {
        return has_run_;
    }

    bool StringOperatorPanelController::dryRun()
    {
        if(tool_ == nullptr){
            return false;
        }
        // 试运行直接走逻辑插件的真实实现，避免面板另写一套算法导致预览与实际结果不一致。
        const bool ran = tool_->run();
        if(!ran){
            qWarning("String operator panel: tool run() returned false, tool iid=%s", tool_->iid().c_str());
        }
        refreshLastRun();
        emit resultChanged();
        emit inputTextChanged();
        return success_;
    }

    bool StringOperatorPanelController::bindUpstream(const QString& candidate)
    {
        if(tool_ == nullptr || candidate.isEmpty()){
            return false;
        }
        agv::core::Process* process = tool_->hostProcess();
        if(process == nullptr){
            qWarning("String operator panel: tool is not attached to a process");
            return false;
        }
        const int split = candidate.lastIndexOf(QLatin1Char('.'));
        if(split <= 0 || split + 1 >= candidate.size()){
            qWarning("String operator panel: invalid candidate %s", qPrintable(candidate));
            return false;
        }
        const QString owner_name = candidate.left(split);
        const QString pin_key = candidate.mid(split + 1);
        agv::core::Tool* owner = process->findTool(owner_name.toStdString(), false);
        if(owner == nullptr){
            qWarning("String operator panel: no sibling tool named %s", qPrintable(owner_name));
            return false;
        }
        const agv::core::Tool* const_owner = owner;
        const agv::core::SourcePin* source_pin = const_owner->getSourcePin(pin_key.toStdString());
        if(source_pin == nullptr || source_pin->desc().spec.major_type != agv::core::DataType::kString){
            qWarning("String operator panel: %s is not a string output", qPrintable(candidate));
            return false;
        }
        if(!tool_->connect(kInputString, const_cast<agv::core::SourcePin*>(source_pin))){
            return false;
        }
        tool_->setPropertyBool(kUseUpstream, true);
        invalidatePreview();
        emit upstreamChanged();
        emit useUpstreamChanged();
        emit inputTextChanged();
        return true;
    }

    void StringOperatorPanelController::unbindUpstream()
    {
        if(tool_ == nullptr){
            return;
        }
        tool_->connect(kInputString, nullptr);
        tool_->setPropertyBool(kUseUpstream, false);
        invalidatePreview();
        emit upstreamChanged();
        emit useUpstreamChanged();
        emit inputTextChanged();
    }

    void StringOperatorPanelController::invalidatePreview()
    {
        // 结果框在界面上很醒目：输入或规则一变，旧结果就不再代表当前配置，必须退回「未运行」。
        if(!has_run_){
            return;
        }
        has_run_ = false;
        success_ = false;
        result_.clear();
        error_message_.clear();
        emit resultChanged();
    }

    void StringOperatorPanelController::refreshLastRun()
    {
        // 结果一律从工具的输出引脚读回：面板不复制算法，也不缓存另一份真相。
        const agv::core::SourcePin* result_pin = constToolView()->getSourcePin(kResult);
        const char* result_text = result_pin != nullptr ? result_pin->dataBuffer().getStringValue() : nullptr;
        result_ = result_text != nullptr ? QString::fromUtf8(result_text) : QString();
        const agv::core::SourcePin* success_pin = constToolView()->getSourcePin(kSuccess);
        const std::optional<bool> success_value = success_pin != nullptr ? success_pin->dataBuffer().getBoolValue() : std::nullopt;
        success_ = success_value.value_or(false);
        const agv::core::SourcePin* error_pin = constToolView()->getSourcePin(kErrorMessage);
        const char* error_text = error_pin != nullptr ? error_pin->dataBuffer().getStringValue() : nullptr;
        error_message_ = error_text != nullptr ? QString::fromUtf8(error_text) : QString();
        has_run_ = true;
    }

}