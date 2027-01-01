/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_panel_controller.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_make_text_panel_controller_h__
#define __agv_toolbox_make_text_panel_controller_h__

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace agv::toolbox {
    class ToolViewModel;
}

namespace agv::toolbox::make_text {

    /// @brief MakeTextTool 的 QML 面板控制器：把格式文本、数据行属性列表与格式映射为 QML 可读写属性，并提供试运行入口。
    /// 数据行以三张等长 Property 列表（RowIndexes / RowData / RowFormats）存储，不创建任何 SinkPin；
    /// RowData 保存 "工具名.引脚名" 形式的上游引用，由逻辑插件在运行时解析上游 SourcePin。
    class MakeTextPanelController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QString formatText READ formatText WRITE setFormatText NOTIFY formatTextChanged)
        Q_PROPERTY(QString toolName READ toolName WRITE setToolName NOTIFY toolNameChanged)
        Q_PROPERTY(QStringList dataBindings READ dataBindings NOTIFY dataBindingsChanged)
        Q_PROPERTY(QStringList dataFormats READ dataFormats NOTIFY dataFormatsChanged)
        Q_PROPERTY(QVariantList dataValues READ dataValues NOTIFY dataValuesChanged)
        Q_PROPERTY(QVariantList sourceTree READ sourceTree NOTIFY sourceTreeChanged)
        Q_PROPERTY(int placeholderCount READ placeholderCount NOTIFY formatTextChanged)
        Q_PROPERTY(bool writeLog READ writeLog WRITE setWriteLog NOTIFY writeLogChanged)
        Q_PROPERTY(bool hasRun READ hasRun NOTIFY hasRunChanged)
        Q_PROPERTY(bool resultOk READ resultOk NOTIFY resultChanged)
        Q_PROPERTY(QString resultText READ resultText NOTIFY resultChanged)
    public:
        QString formatText() const;
        QString toolName() const;
        void setToolName(const QString& value);
        /// @brief QML 面板直接调用本方法更新 FormatText，必须保持 Q_INVOKABLE 以便写回 Tool 属性。
        Q_INVOKABLE void setFormatText(const QString& value);
        QStringList dataBindings() const;
        QStringList dataFormats() const;
        QVariantList dataValues() const;
        QVariantList sourceTree() const;
        int placeholderCount() const;
        bool writeLog() const;
        bool hasRun() const;
        bool resultOk() const;
        QString resultText() const;
        explicit MakeTextPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent = nullptr);

    signals:
        void formatTextChanged();
        void toolNameChanged();
        void dataBindingsChanged();
        void dataFormatsChanged();
        void dataValuesChanged();
        void sourceTreeChanged();
        void writeLogChanged();
        void hasRunChanged();
        void resultChanged();

    public slots:
        /// @brief 把第 index 行的数据链接改为 "工具名.引脚名" 指向的上游输出；key 为空表示解除绑定。
        void bindData(int index, const QString& key);
        /// @brief 重新枚举同流程其他工具的有效 SourcePin 并刷新数据源树（打开选择器前调用可拿到最新值）。
        void refreshSourceTree();
        void setDataFormat(int index, const QString& format);
        void addData();
        void removeData(int index);
        void moveDataUp(int index);
        void moveDataDown(int index);
        void setWriteLog(bool value);
        void runOnce();
        /// @brief 确认：执行一次并把结果留在面板上（对齐 QML 预览态行为）。
        void confirm();
        /// @brief 取消：清空本次试运行结果，已配置的属性与链接保持不变。
        void cancel();
        /// @brief 重置：恢复默认格式文本、三行数据链接与格式符、写日志开关。
        void reset();

    private:
        int rowCount() const;
        QString rowBinding(int index) const;
        QString rowValueText(int index) const;
        QString defaultFormatForType(const QString& type) const;
        /// @brief 读取当前全部行的数据链接与格式符，供增删/移动后整体回写属性列表。
        void collectRows(QStringList* data, QStringList* formats) const;
        /// @brief 整体回写 RowIndexes / RowData / RowFormats（编号重置为 1..N，三表等长）。
        bool applyRows(const QStringList& data, const QStringList& formats);
        void refreshResult();
        /// @brief 配置变更后让上一次试运行结果过期，避免面板继续展示「旧的成功」。
        void invalidatePreview();
        void notifyDataChanged();

        agv::toolbox::ToolViewModel* view_model_ = nullptr;
        bool has_run_ = false;
        bool result_ok_ = false;
        QString result_text_;
    };

}

#endif
