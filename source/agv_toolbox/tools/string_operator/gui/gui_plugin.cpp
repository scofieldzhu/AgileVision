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
#include "string_operator_panel_controller.h"
#include "string_operator_tool_contract.h"
#include "string_operator_tool_panel.h"
#include "tool_view_model.h"

namespace agv::toolbox::string_operator {

    /// @brief StringOperatorTool 的 GUI 插件：同时提供 QML 面板与 QWidget 兜底面板。
    class StringOperatorToolGuiPlugin final : public QObject, public agv::toolbox::ToolGuiPlugin, public agv::toolbox::ToolQmlPanel
    {
        Q_OBJECT
        Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")
        Q_INTERFACES(agv::toolbox::ToolGuiPlugin agv::toolbox::ToolQmlPanel)
    public:
        QString toolClsId() const override;
        QString displayName() const override;
        QWidget* createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent) override;
        QQuickItem* createQuickPanel(agv::toolbox::ToolViewModel* view_model, QQuickItem* parent) override;
    };

    QString StringOperatorToolGuiPlugin::toolClsId() const
    {
        return QString::fromLatin1(kClsId);
    }

    QString StringOperatorToolGuiPlugin::displayName() const
    {
        return QString::fromUtf8(kDisplayName);
    }

    QWidget* StringOperatorToolGuiPlugin::createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent)
    {
        auto* panel = new StringOperatorToolPanel(parent);
        agv::toolbox::BindToolPropertyPanel(*panel, view_model);
        return panel;
    }

    QQuickItem* StringOperatorToolGuiPlugin::createQuickPanel(agv::toolbox::ToolViewModel* view_model, QQuickItem* parent)
    {
        QQmlEngine* engine = parent != nullptr ? qmlEngine(parent) : nullptr;
        if(engine == nullptr){
            delete view_model;
            return nullptr;
        }
        QQmlComponent component(engine, QUrl(QStringLiteral("qrc:/agv_toolbox/string_operator/StringOperatorToolPanel.qml")));
        if(component.isError()){
            qWarning("StringOperatorToolPanel.qml load failed: %s", qPrintable(component.errorString()));
            delete view_model;
            return nullptr;
        }
        auto* controller = new StringOperatorPanelController(view_model);
        QQuickItem* item = qobject_cast<QQuickItem*>(component.createWithInitialProperties(
            {{QStringLiteral("toolController"), QVariant::fromValue(static_cast<QObject*>(controller))}}));
        if(item == nullptr){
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
