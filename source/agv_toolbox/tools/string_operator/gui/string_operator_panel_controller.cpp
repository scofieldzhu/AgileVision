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
#include <QDebug>
#include "string_operator_tool_contract.h"
#include "agv_uikit/source_pin_tree.h"
#include "tool_view_model.h"

namespace agv::toolbox::string_operator {

    namespace
    {
        agv::uikit::SourcePinTypeFilter StringSourceFilter()
        {
            agv::uikit::SourcePinTypeFilter filter;
            filter.allow_bool = false;
            filter.allow_int = false;
            filter.allow_float = false;
            filter.allow_string = true;
            return filter;
        }

        QString StringOrDefault(const QVariant& value, const QString& fallback)
        {
            return value.isValid() ? value.toString() : fallback;
        }

        int IntOrDefault(const QVariant& value, int fallback)
        {
            return value.isValid() ? value.toInt() : fallback;
        }
    }

    StringOperatorPanelController::StringOperatorPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent)
        : QObject(parent), view_model_(view_model)
    {
        if(view_model_ != nullptr){
            view_model_->setParent(this);
        }
    }

    QString StringOperatorPanelController::toolName() const
    {
        return view_model_ != nullptr ? view_model_->toolName() : QString();
    }

    void StringOperatorPanelController::setToolName(const QString& value)
    {
        if(view_model_ != nullptr){
            view_model_->setToolName(value);
        }
        // 无论接受与否都通知界面回读真值，避免输入框与工具实例名脱节。
        emit toolNameChanged();
    }

    QString StringOperatorPanelController::operation() const
    {
        if(view_model_ == nullptr){
            return QString::fromLatin1(kOpTrim);
        }
        return StringOrDefault(view_model_->propertyValue(kOperation), QString::fromLatin1(kOpTrim));
    }

    void StringOperatorPanelController::setOperation(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kOperation, value)){
            invalidatePreview();
            emit operationChanged();
        }
    }

    QString StringOperatorPanelController::manualInput() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return StringOrDefault(view_model_->propertyValue(kManualInput), QString());
    }

    void StringOperatorPanelController::setManualInput(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kManualInput, value)){
            invalidatePreview();
            emit manualInputChanged();
            emit inputTextChanged();
        }
    }

    bool StringOperatorPanelController::useUpstream() const
    {
        return view_model_ != nullptr && view_model_->propertyValue(kUseUpstream).toBool();
    }

    void StringOperatorPanelController::setUseUpstream(bool value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kUseUpstream, value)){
            invalidatePreview();
            emit useUpstreamChanged();
            emit inputTextChanged();
        }
    }

    int StringOperatorPanelController::startIndex() const
    {
        return view_model_ != nullptr ? view_model_->propertyValue(kStartIndex).toInt() : 0;
    }

    void StringOperatorPanelController::setStartIndex(int value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kStartIndex, value)){
            invalidatePreview();
            emit startIndexChanged();
        }
    }

    int StringOperatorPanelController::length() const
    {
        return view_model_ != nullptr ? view_model_->propertyValue(kLength).toInt() : 0;
    }

    void StringOperatorPanelController::setLength(int value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kLength, value)){
            invalidatePreview();
            emit lengthChanged();
        }
    }

    QString StringOperatorPanelController::delimiter() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return StringOrDefault(view_model_->propertyValue(kDelimiter), QString());
    }

    void StringOperatorPanelController::setDelimiter(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kDelimiter, value)){
            invalidatePreview();
            emit delimiterChanged();
        }
    }

    int StringOperatorPanelController::segmentIndex() const
    {
        return view_model_ != nullptr ? IntOrDefault(view_model_->propertyValue(kSegmentIndex), 1) : 1;
    }

    void StringOperatorPanelController::setSegmentIndex(int value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kSegmentIndex, value)){
            invalidatePreview();
            emit segmentIndexChanged();
        }
    }

    QString StringOperatorPanelController::findText() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return StringOrDefault(view_model_->propertyValue(kFindText), QString());
    }

    void StringOperatorPanelController::setFindText(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kFindText, value)){
            invalidatePreview();
            emit findTextChanged();
        }
    }

    QString StringOperatorPanelController::replaceText() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return StringOrDefault(view_model_->propertyValue(kReplaceText), QString());
    }

    void StringOperatorPanelController::setReplaceText(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kReplaceText, value)){
            invalidatePreview();
            emit replaceTextChanged();
        }
    }

    QString StringOperatorPanelController::appendText() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return StringOrDefault(view_model_->propertyValue(kAppendText), QString());
    }

    void StringOperatorPanelController::setAppendText(const QString& value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kAppendText, value)){
            invalidatePreview();
            emit appendTextChanged();
        }
    }

    int StringOperatorPanelController::caseTarget() const
    {
        return view_model_ != nullptr ? IntOrDefault(view_model_->propertyValue(kCaseTarget), kCaseUpper) : kCaseUpper;
    }

    void StringOperatorPanelController::setCaseTarget(int value)
    {
        if(view_model_ != nullptr && view_model_->setPropertyValue(kCaseTarget, value)){
            invalidatePreview();
            emit caseTargetChanged();
        }
    }

    QString StringOperatorPanelController::inputText() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        if(!view_model_->propertyValue(kUseUpstream).toBool()){
            return StringOrDefault(view_model_->propertyValue(kManualInput), QString());
        }
        const QVariant value = view_model_->sinkPinValue(kInputString);
        return value.isValid() ? value.toString() : QString();
    }

    QString StringOperatorPanelController::upstreamSource() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return view_model_->sinkSourceReference(kInputString);
    }

    bool StringOperatorPanelController::upstreamBound() const
    {
        return view_model_ != nullptr && view_model_->isSourceConnected(kInputString);
    }

    QVariantList StringOperatorPanelController::sourceTree() const
    {
        // 数据源树由纯 UI 层构建：ViewModel 先把领域工具投影为快照，再按 STRING 过滤。
        if(view_model_ == nullptr){
            return QVariantList();
        }
        return agv::uikit::BuildSourcePinTree(view_model_->captureSourceTree(), StringSourceFilter());
    }

    void StringOperatorPanelController::refreshSourceTree()
    {
        emit upstreamChanged();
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
        if(view_model_ == nullptr){
            return false;
        }
        // 试运行直接走逻辑插件的真实实现，避免面板另写一套算法导致预览与实际结果不一致。
        const bool ran = view_model_->run();
        if(!ran){
            qWarning("String operator panel: tool run() returned false, tool iid=%s", qPrintable(view_model_->toolIid()));
        }
        refreshLastRun();
        emit resultChanged();
        emit inputTextChanged();
        return success_;
    }

    bool StringOperatorPanelController::bindUpstream(const QString& candidate)
    {
        if(view_model_ == nullptr || candidate.isEmpty()){
            return false;
        }
        agv::toolbox::ToolSourcePinRef resolved;
        if(!view_model_->resolveSourcePin(candidate, StringSourceFilter(), &resolved)){
            qWarning("String operator panel: %s is not a resolvable string output", qPrintable(candidate));
            return false;
        }
        if(!view_model_->connectSource(kInputString, candidate)){
            return false;
        }
        view_model_->setPropertyValue(kUseUpstream, true);
        invalidatePreview();
        emit upstreamChanged();
        emit useUpstreamChanged();
        emit inputTextChanged();
        return true;
    }

    void StringOperatorPanelController::unbindUpstream()
    {
        if(view_model_ == nullptr){
            return;
        }
        view_model_->disconnectSource(kInputString);
        view_model_->setPropertyValue(kUseUpstream, false);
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
        if(view_model_ == nullptr){
            result_.clear();
            success_ = false;
            error_message_.clear();
            has_run_ = true;
            return;
        }
        result_ = view_model_->sourcePinValue(kResult).toString();
        success_ = view_model_->sourcePinValue(kSuccess).toBool();
        error_message_ = view_model_->sourcePinValue(kErrorMessage).toString();
        has_run_ = true;
    }

}
