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
#include "condition_branch_tool_panel.h"
#include "condition_branch_tool_contract.h"
#include "agv_tool_gui_interface.h"

namespace agv::toolbox::condition_branch {

    /// @brief Condition Branch Tool 的 GUI 插件：宿主按 IID 经 QPluginLoader 加载，再按 toolClsId 与逻辑插件配对。
    class ConditionBranchToolGuiPlugin final : public QObject, public agv::toolbox::ToolGuiPlugin
    {
        Q_OBJECT
        Q_PLUGIN_METADATA(IID AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID FILE "tool.json")
        Q_INTERFACES(agv::toolbox::ToolGuiPlugin)
    public:
        QString toolClsId() const override;
        QString displayName() const override;
        QWidget* createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent) override;
    };

    QString ConditionBranchToolGuiPlugin::toolClsId() const
    {
        return QString::fromLatin1(kClsId);
    }

    QString ConditionBranchToolGuiPlugin::displayName() const
    {
        return QString::fromLatin1(kDisplayName);
    }

    QWidget* ConditionBranchToolGuiPlugin::createPanel(agv::toolbox::ToolViewModel* view_model, QWidget* parent)
    {
        auto* panel = new ConditionBranchToolPanel(parent);
        agv::toolbox::BindToolPropertyPanel(*panel, view_model);
        return panel;
    }

}

#include "gui_plugin.moc"
