/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_shell.cpp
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
#include "studio_shell.h"
#include "studio_controller.h"
#include <QHBoxLayout>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScrollArea>
#include <QVBoxLayout>

namespace agv::studio {

    StudioShell::StudioShell(StudioController* controller, QWidget* parent)
        : QWidget(parent), controller_(controller)
    {
        setWindowTitle(QStringLiteral("AGV Studio"));
        setMinimumSize(1180, 760);

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        quick_ = new QQuickWidget(this);
        quick_->setResizeMode(QQuickWidget::SizeRootObjectToView);
        layout->addWidget(quick_, 1);

        panel_container_ = new QWidget(this);
        panel_container_->setFixedWidth(340);
        panel_container_->setVisible(false);
        // 插件面板是原生 QWidget，统一套用深色主题样式，避免白底与 QML 界面割裂。
        panel_container_->setStyleSheet(QStringLiteral(
            "QWidget { background-color: #141a24; color: #d8e2f0; }"
            "QLineEdit { background-color: #0d121a; color: #d8e2f0; border: 1px solid #263042; border-radius: 4px; padding: 2px 4px; }"
            "QLabel { color: #8a97ab; }"
            "QPushButton { background-color: #1f2a3d; color: #d8e2f0; border: 1px solid #2b394f; border-radius: 4px; padding: 2px 8px; }"));
        auto* panel_layout = new QVBoxLayout(panel_container_);
        panel_layout->setContentsMargins(0, 0, 0, 0);
        panel_scroll_ = new QScrollArea(panel_container_);
        panel_scroll_->setWidgetResizable(true);
        panel_layout->addWidget(panel_scroll_);
        layout->addWidget(panel_container_, 0);

        if(controller_ != nullptr){
            connect(controller_, &StudioController::selectedChanged, this, &StudioShell::refreshPanel);
        }
    }

    StudioShell::~StudioShell() = default;

    void StudioShell::loadMain()
    {
        if(quick_ == nullptr){
            return;
        }
        quick_->engine()->addImportPath(QStringLiteral(":/qt/qml"));
        quick_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AgvStudio/Main.qml")));
        QObject* root = quick_->rootObject();
        if(root != nullptr){
            connect(root, SIGNAL(closeRequested()), this, SLOT(close()));
        }
    }

    void StudioShell::refreshPanel()
    {
        QWidget* old_panel = panel_scroll_->takeWidget();
        if(old_panel != nullptr){
            old_panel->deleteLater();
        }
        QWidget* panel = controller_ != nullptr ? controller_->createSelectedPluginPanel(panel_scroll_) : nullptr;
        if(panel == nullptr){
            panel_container_->setVisible(false);
            return;
        }
        panel_scroll_->setWidget(panel);
        panel_container_->setVisible(true);
    }

}
