/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: gui_plugin.cpp
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 *  
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *  
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *  
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */
#include "image_source_tool_panel.h"
#include "image_source_panel_controller.h"
#include "image_source_tool_contract.h"
#include "agv_tool_gui_interface.h"
#include "tool_view_model.h"
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>

namespace agv::toolbox::image_source {

    /// @brief ImageSourceTool 的 GUI 插件：按 IID 经 QPluginLoader 加载，meta 见 tool.json。
    class ImageSourceToolGuiPlugin final : public QObject, public agv::toolbox::ToolGuiPlugin, public agv::toolbox::ToolQmlPanel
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

    QString ImageSourceToolGuiPlugin::toolClsId() const
    {
        return QString::fromLatin1(kClsId);
    }

    QString ImageSourceToolGuiPlugin::displayName() const
    {
        return QString::fromUtf8(kDisplayName);
    }

    QWidget* ImageSourceToolGuiPlugin::createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent)
    {
        auto* panel = new ImageSourceToolPanel(parent);
        auto* controller = new ImageSourcePanelController(view_model, panel);
        panel->bindController(controller);
        return panel;
    }

    QQuickItem* ImageSourceToolGuiPlugin::createQuickPanel(agv::toolbox::ToolViewModel* view_model, QQuickItem* parent)
    {
        QQmlEngine* engine = parent != nullptr ? qmlEngine(parent) : nullptr;
        if(engine == nullptr){
            delete view_model;
            return nullptr;
        }
        QQmlComponent component(engine, QUrl(QStringLiteral("qrc:/agv_toolbox/image_source/ImageSourceToolPanel.qml")));
        if(component.isError()){
            qWarning("ImageSourceToolPanel.qml load failed: %s", qPrintable(component.errorString()));
            delete view_model;
            return nullptr;
        }
        auto* controller = new ImageSourcePanelController(view_model);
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
