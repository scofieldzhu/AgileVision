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
#include "make_text_panel_controller.h"
#include "make_text_tool_contract.h"
#include "make_text_tool_panel.h"
#include "tool_view_model.h"

namespace agv::toolbox::make_text {

    /// @brief MakeTextTool 的 GUI 插件：同时提供 QML 面板（MakeTextToolPanel.qml）与 QWidget 兜底面板。
    class MakeTextToolGuiPlugin final : public QObject, public agv::toolbox::ToolGuiPlugin, public agv::toolbox::ToolQmlPanel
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

    QString MakeTextToolGuiPlugin::toolClsId() const
    {
        return QString::fromLatin1(kClsId);
    }

    QString MakeTextToolGuiPlugin::displayName() const
    {
        return QString::fromUtf8(kDisplayName);
    }

    QWidget* MakeTextToolGuiPlugin::createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent)
    {
        auto* panel = new MakeTextToolPanel(parent);
        agv::toolbox::BindToolPropertyPanel(*panel, view_model);
        return panel;
    }

    QQuickItem* MakeTextToolGuiPlugin::createQuickPanel(agv::toolbox::ToolViewModel* view_model, QQuickItem* parent)
    {
        QQmlEngine* engine = parent != nullptr ? qmlEngine(parent) : nullptr;
        if(engine == nullptr){
            delete view_model;
            return nullptr;
        }
        QQmlComponent component(engine, QUrl(QStringLiteral("qrc:/agv_toolbox/make_text/MakeTextToolPanel.qml")));
        if(component.isError()){
            qWarning("MakeTextToolPanel.qml load failed: %s", qPrintable(component.errorString()));
            delete view_model;
            return nullptr;
        }
        auto* controller = new MakeTextPanelController(view_model);
        QQuickItem* item = qobject_cast<QQuickItem*>(component.createWithInitialProperties(
            {{QStringLiteral("toolController"), QVariant::fromValue(static_cast<QObject*>(controller))}}));
        if(item == nullptr){
            qWarning("MakeTextToolPanel.qml create failed: %s", qPrintable(component.errorString()));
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
