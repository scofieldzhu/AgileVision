/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_panel_controller.h
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */
#ifndef __agv_toolbox_string_operator_panel_controller_h__
#define __agv_toolbox_string_operator_panel_controller_h__

#include <QObject>
#include <QString>
#include <QVariantList>

namespace agv::toolbox {
    class ToolViewModel;
}

namespace agv::toolbox::string_operator {

    /// @brief StringOperatorTool 的 QML 面板控制器：把工具属性映射为 QML 可读写属性，并提供试运行入口。
    class StringOperatorPanelController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QString operation READ operation WRITE setOperation NOTIFY operationChanged)
        Q_PROPERTY(QString toolName READ toolName WRITE setToolName NOTIFY toolNameChanged)
        Q_PROPERTY(QString manualInput READ manualInput WRITE setManualInput NOTIFY manualInputChanged)
        Q_PROPERTY(bool useUpstream READ useUpstream WRITE setUseUpstream NOTIFY useUpstreamChanged)
        Q_PROPERTY(int startIndex READ startIndex WRITE setStartIndex NOTIFY startIndexChanged)
        Q_PROPERTY(int length READ length WRITE setLength NOTIFY lengthChanged)
        Q_PROPERTY(QString delimiter READ delimiter WRITE setDelimiter NOTIFY delimiterChanged)
        Q_PROPERTY(int segmentIndex READ segmentIndex WRITE setSegmentIndex NOTIFY segmentIndexChanged)
        Q_PROPERTY(QString findText READ findText WRITE setFindText NOTIFY findTextChanged)
        Q_PROPERTY(QString replaceText READ replaceText WRITE setReplaceText NOTIFY replaceTextChanged)
        Q_PROPERTY(QString appendText READ appendText WRITE setAppendText NOTIFY appendTextChanged)
        Q_PROPERTY(int caseTarget READ caseTarget WRITE setCaseTarget NOTIFY caseTargetChanged)
        Q_PROPERTY(QString inputText READ inputText NOTIFY inputTextChanged)
        Q_PROPERTY(QString upstreamSource READ upstreamSource NOTIFY upstreamChanged)
        Q_PROPERTY(bool upstreamBound READ upstreamBound NOTIFY upstreamChanged)
        Q_PROPERTY(QVariantList sourceTree READ sourceTree NOTIFY upstreamChanged)
        Q_PROPERTY(QString result READ result NOTIFY resultChanged)
        Q_PROPERTY(bool success READ success NOTIFY resultChanged)
        Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY resultChanged)
        Q_PROPERTY(bool hasRun READ hasRun NOTIFY resultChanged)
    public:
        QString operation() const;
        void setOperation(const QString& value);
        QString toolName() const;
        void setToolName(const QString& value);
        QString manualInput() const;
        void setManualInput(const QString& value);
        bool useUpstream() const;
        void setUseUpstream(bool value);
        int startIndex() const;
        void setStartIndex(int value);
        int length() const;
        void setLength(int value);
        QString delimiter() const;
        void setDelimiter(const QString& value);
        int segmentIndex() const;
        void setSegmentIndex(int value);
        QString findText() const;
        void setFindText(const QString& value);
        QString replaceText() const;
        void setReplaceText(const QString& value);
        QString appendText() const;
        void setAppendText(const QString& value);
        int caseTarget() const;
        void setCaseTarget(int value);
        QString inputText() const;
        QString upstreamSource() const;
        bool upstreamBound() const;
        QVariantList sourceTree() const;
        QString result() const;
        bool success() const;
        QString errorMessage() const;
        bool hasRun() const;
        explicit StringOperatorPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent = nullptr);

    signals:
        void operationChanged();
        void toolNameChanged();
        void manualInputChanged();
        void useUpstreamChanged();
        void startIndexChanged();
        void lengthChanged();
        void delimiterChanged();
        void segmentIndexChanged();
        void findTextChanged();
        void replaceTextChanged();
        void appendTextChanged();
        void caseTargetChanged();
        void inputTextChanged();
        void upstreamChanged();
        void resultChanged();

    public slots:
        /// @brief 用当前输入与规则执行一次工具，并把结果/成功标记/失败原因同步到面板。
        bool dryRun();
        /// @brief 按 “工具名.引脚名” 绑定上游字符串输出；失败返回 false。
        bool bindUpstream(const QString& candidate);
        /// @brief 重新枚举同流程其他工具的字符串 SourcePin 并刷新数据源树（打开选择器前调用可拿到最新值）。
        void refreshSourceTree();
        /// @brief 解除上游绑定并切回手动输入。
        void unbindUpstream();

    private:
        void refreshLastRun();
        /// @brief 配置变更后让上一次试运行的结果过期，避免面板继续展示「旧的成功」。
        void invalidatePreview();

        agv::toolbox::ToolViewModel* view_model_ = nullptr;
        QString result_;
        QString error_message_;
        bool success_ = false;
        bool has_run_ = false;
    };

}

#endif
