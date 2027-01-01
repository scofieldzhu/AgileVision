/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_shell.h
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */

#ifndef __studio_shell_h__
#define __studio_shell_h__

#include <QString>
#include <QWidget>

class QQuickItem;
class QQuickWidget;
class QResizeEvent;

namespace agv::studio {

    class StudioController;

    /// @brief Studio 宿主窗口：QML 界面（QQuickWidget）承载 Studio；GUI 插件面板以原生
    /// QWidget 覆盖在属性面板内容区（QML 暴露的 pluginHost），实现用插件页面替换通用属性页。
    class StudioShell : public QWidget
    {
        Q_OBJECT
    public:
        QQuickWidget* quickWidget() const{ return quick_; }
        /// @brief 设置 QML 源（须在 rootContext 上下文属性设置之后调用）。
        void loadMain();

        explicit StudioShell(StudioController* controller, QWidget* parent = nullptr);
        ~StudioShell() override;

    protected:
        void resizeEvent(QResizeEvent* event) override;

    private:
        void refreshPanel();
        void updatePanelGeometry();

        StudioController* controller_ = nullptr;
        QQuickWidget* quick_ = nullptr;
        QWidget* current_panel_ = nullptr;
        QQuickItem* current_quick_panel_ = nullptr;
        QQuickItem* panel_host_ = nullptr;
        QString panel_tool_id_;
    };

}

#endif
