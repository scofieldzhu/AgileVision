/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_shell.h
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
#ifndef __studio_shell_h__
#define __studio_shell_h__

#include <QWidget>

class QQuickWidget;
class QScrollArea;

namespace agv::studio {

    class StudioController;

    /// @brief Studio 宿主窗口：QML 界面（QQuickWidget）+ 右侧插件面板容器（QWidget）。
    /// 选中插件工具时，由 GUI 插件创建的面板显示在右侧；非插件工具时隐藏。
    class StudioShell : public QWidget
    {
        Q_OBJECT
    public:
        explicit StudioShell(StudioController* controller, QWidget* parent = nullptr);
        ~StudioShell() override;
        QQuickWidget* quickWidget() const{ return quick_; }
        /// @brief 设置 QML 源（须在 rootContext 上下文属性设置之后调用）。
        void loadMain();

    private slots:
        void refreshPanel();

    private:
        StudioController* controller_ = nullptr;
        QQuickWidget* quick_ = nullptr;
        QWidget* panel_container_ = nullptr;
        QScrollArea* panel_scroll_ = nullptr;
    };

}

#endif
