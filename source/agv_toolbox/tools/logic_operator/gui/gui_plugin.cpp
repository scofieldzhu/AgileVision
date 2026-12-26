/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: gui_plugin.cpp
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include "agv_tool_gui_interface.h"
#include "logic_operator_panel_controller.h"
#include "logic_operator_tool_contract.h"
#include "logic_operator_tool_panel.h"

namespace agv::toolbox::logic_operator {

    /// @brief LogicOperatorTool 的 GUI 插件：同时提供 QML 面板（LogicOperatorToolPanel.qml）与 QWidget 兜底面板。
    class LogicOperatorToolGuiPlugin final : public QObject, public agv::toolbox::ToolGuiPlugin, public agv::toolbox::ToolQmlPanel
    {
        Q_OBJECT
        Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")
        Q_INTERFACES(agv::toolbox::ToolGuiPlugin agv::toolbox::ToolQmlPanel)
    public:
        QString toolClsId() const override;
        QString displayName() const override;
        QWidget* createPanel(agv::core::Tool* tool, QWidget* parent) override;
        QQuickItem* createQuickPanel(agv::core::Tool* tool, QQuickItem* parent) override;
    };

    QString LogicOperatorToolGuiPlugin::toolClsId() const
    {
        return QString::fromLatin1(kClsId);
    }

    QString LogicOperatorToolGuiPlugin::displayName() const
    {
        return QString::fromUtf8(kDisplayName);
    }

    QWidget* LogicOperatorToolGuiPlugin::createPanel(agv::core::Tool* tool, QWidget* parent)
    {
        auto* panel = new LogicOperatorToolPanel(parent);
        panel->bindTool(tool);
        return panel;
    }

    QQuickItem* LogicOperatorToolGuiPlugin::createQuickPanel(agv::core::Tool* tool, QQuickItem* parent)
    {
        QQmlEngine* engine = parent != nullptr ? qmlEngine(parent) : nullptr;
        if(engine == nullptr){
            return nullptr;
        }
        QQmlComponent component(engine, QUrl(QStringLiteral("qrc:/agv_toolbox/logic_operator/LogicOperatorToolPanel.qml")));
        if(component.isError()){
            qWarning("LogicOperatorToolPanel.qml load failed: %s", qPrintable(component.errorString()));
            return nullptr;
        }
        auto* controller = new LogicOperatorPanelController(tool);
        QQuickItem* item = qobject_cast<QQuickItem*>(component.createWithInitialProperties(
            {{QStringLiteral("toolController"), QVariant::fromValue(static_cast<QObject*>(controller))}}));
        if(item == nullptr){
            qWarning("LogicOperatorToolPanel.qml create failed: %s", qPrintable(component.errorString()));
            delete controller;
            return nullptr;
        }
        controller->setParent(item);
        item->setParentItem(parent);
        item->setWidth(parent->width());
        item->setHeight(parent->height());
        return item;
    }

}

#include "gui_plugin.moc"
