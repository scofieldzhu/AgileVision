/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: agv_tool_gui_interface.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_agv_tool_gui_interface_h__
#define __agv_toolbox_agv_tool_gui_interface_h__

#include <QObject>
#include <QString>
#include <QtPlugin>

class QWidget;
class QQuickItem;

/// @brief 所有工具 GUI 插件共用的接口 IID；Q_PLUGIN_METADATA / Q_DECLARE_INTERFACE 都引用它。
#define AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID "com.agilevision.toolbox.ToolGuiPlugin/1.0"
/// @brief 工具 QML 面板插件接口 IID（与 ToolGuiPlugin 可同时实现）。
#define AGV_TOOLBOX_TOOL_QML_PANEL_IID "com.agilevision.toolbox.ToolQmlPanel/1.0"

namespace agv::toolbox {

    class ToolViewModel;

    /// @brief 每个工具 GUI 插件实现的抽象接口（View 层工厂）：宿主据此拿 clsid 与配置面板，并与逻辑插件配对。
    /// 插件只接收 ViewModel（ToolViewModel），不接触也不包含 agv::core 领域类型。
    class ToolGuiPlugin
    {
    public:
        virtual ~ToolGuiPlugin() = default;
        /// @brief 关联的逻辑工具 clsid（来自逻辑子工程的契约头）。
        virtual QString toolClsId() const = 0;
        /// @brief 工具显示名。
        virtual QString displayName() const = 0;
        /// @brief 用 ViewModel 创建该工具的配置面板（QWidget）；view_model 可为空。
        /// 所有权：view_model 一经传入即由插件接管（挂到返回面板下）；返回 nullptr 时插件须释放它。
        virtual QWidget* createPanel(ToolViewModel* view_model, QWidget* parent = nullptr) = 0;
        /// @brief 切换界面语言（locale 如 "zh_CN"）；宿主语言变化时调用，默认不处理。
        virtual void setLanguage(const QString& locale){ Q_UNUSED(locale); }
    };

    /// @brief QML 面板插件接口：工具 GUI 用 QML 实现时实现本接口，宿主优先创建 QML 面板。
    class ToolQmlPanel
    {
    public:
        virtual ~ToolQmlPanel() = default;
        /// @brief 用 ViewModel 创建 QML 面板（QQuickItem），parent 为宿主属性面板的宿主项；实现需 setParentItem(parent)。
        /// 所有权：view_model 一经传入即由插件接管（挂到返回面板或面板控制器下）；返回 nullptr 时插件须释放它。
        virtual QQuickItem* createQuickPanel(ToolViewModel* view_model, QQuickItem* parent) = 0;
    };

}

Q_DECLARE_INTERFACE(agv::toolbox::ToolGuiPlugin, AGV_TOOLBOX_TOOL_GUI_PLUGIN_IID)
Q_DECLARE_INTERFACE(agv::toolbox::ToolQmlPanel, AGV_TOOLBOX_TOOL_QML_PANEL_IID)

#endif
