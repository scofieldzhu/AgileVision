/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_panel_controller.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_logic_operator_panel_controller_h__
#define __agv_toolbox_logic_operator_panel_controller_h__

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace agv::toolbox {
    class ToolViewModel;
}

namespace agv::toolbox::logic_operator {

    /// @brief LogicOperatorTool 的 QML 面板控制器：把工具属性与引脚连接映射为 QML 可读写属性，并提供试运行入口。
    /// 运算数据行与真实引脚一一对应：第 n 行同时映射 Bool 引脚 DataN 与 Int 引脚 ValueN，
    /// 由订阅候选的输出类型决定连接哪一族引脚；引脚直连是唯一运行时真相源，控制器不缓存另一份绑定。
    class LogicOperatorPanelController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QString operation READ operation WRITE setOperation NOTIFY operationChanged)
        Q_PROPERTY(QString toolName READ toolName WRITE setToolName NOTIFY toolNameChanged)
        Q_PROPERTY(QStringList dataBindings READ dataBindings NOTIFY dataBindingsChanged)
        Q_PROPERTY(QVariantList sourceTree READ sourceTree NOTIFY sourceTreeChanged)
        Q_PROPERTY(QVariantList inputValues READ inputValues NOTIFY inputValuesChanged)
        Q_PROPERTY(bool continuous READ continuous WRITE setContinuous NOTIFY continuousChanged)
        Q_PROPERTY(bool hasRun READ hasRun NOTIFY hasRunChanged)
        Q_PROPERTY(bool resultOk READ resultOk NOTIFY resultChanged)
        Q_PROPERTY(int moduleStatus READ moduleStatus NOTIFY resultChanged)
        Q_PROPERTY(int resultBool READ resultBool NOTIFY resultChanged)
        Q_PROPERTY(QString resultString READ resultString NOTIFY resultChanged)
    public:
        QString operation() const;
        void setOperation(const QString& value);
        QString toolName() const;
        void setToolName(const QString& value);
        QStringList dataBindings() const;
        QVariantList sourceTree() const;
        QVariantList inputValues() const;
        bool continuous() const;
        bool hasRun() const;
        bool resultOk() const;
        int moduleStatus() const;
        int resultBool() const;
        QString resultString() const;
        explicit LogicOperatorPanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent = nullptr);

    signals:
        void operationChanged();
        void toolNameChanged();
        void dataBindingsChanged();
        void sourceTreeChanged();
        void inputValuesChanged();
        void continuousChanged();
        void hasRunChanged();
        void resultChanged();

    public slots:
        /// @brief 把第 index 行订阅到 "工具名.引脚名" 指向的上游 Bool/Int 输出；key 为空表示解除订阅。
        void bindData(int index, const QString& key);
        /// @brief 重新枚举同流程其他工具的 Bool/Int SourcePin 并刷新数据源树（打开选择器前调用可拿到最新值）。
        void refreshSourceTree();
        void addData();
        void removeData(int index);
        void runOnce();
        /// @brief 确认：执行一次并把结果留在面板上（对齐 QML 预览态行为）。
        void confirm();
        /// @brief 取消：关闭连续执行并清空本次试运行结果，已配置的属性与订阅保持不变。
        void cancel();
        /// @brief 重置：解除全部订阅并恢复默认运算类型、行数与连续执行开关。
        void reset();
        void setContinuous(bool value);

    private:
        int rowCount() const;
        QString rowBinding(int index) const;
        QString rowValueText(int index) const;
        void clearRow(int index);
        void moveRowBinding(int from, int to);
        void trimRows(int target_count);
        void refreshResult();
        /// @brief 配置变更后让上一次试运行结果过期，避免面板继续展示「旧的成功」。
        void invalidatePreview();
        void notifyDataChanged();

        agv::toolbox::ToolViewModel* view_model_ = nullptr;
        bool has_run_ = false;
        bool result_ok_ = false;
        int module_status_ = 0;
        int result_bool_ = 0;
        QString result_string_;
    };

}

#endif
