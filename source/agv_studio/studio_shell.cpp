/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_shell.cpp
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */

#include "studio_shell.h"
#include "studio_controller.h"
#include <QHBoxLayout>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QResizeEvent>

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
        layout->addWidget(quick_);

        if(controller_ != nullptr){
            connect(controller_, &StudioController::selectedChanged, this, &StudioShell::refreshPanel);
        }
    }

    StudioShell::~StudioShell()
    {
        // QML 根对象在 QQuickWidget 销毁时触发几何变化，若不先断开，会在本类析构后回调。
        if(panel_host_ != nullptr){
            panel_host_->disconnect(this);
        }
        disconnect(controller_, nullptr, this, nullptr);
    }

    void StudioShell::loadMain()
    {
        if(quick_ == nullptr){
            return;
        }
        quick_->engine()->addImportPath(QStringLiteral(":/qt/qml"));
        quick_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AgvStudio/Main.qml")));
        QObject* root = quick_->rootObject();
        if(root == nullptr){
            return;
        }
        connect(root, SIGNAL(closeRequested()), this, SLOT(close()));
        panel_host_ = root->findChild<QQuickItem*>(QStringLiteral("pluginHost"));
        if(panel_host_ != nullptr){
            connect(panel_host_, &QQuickItem::widthChanged, this, &StudioShell::updatePanelGeometry);
            connect(panel_host_, &QQuickItem::heightChanged, this, &StudioShell::updatePanelGeometry);
            connect(panel_host_, &QQuickItem::xChanged, this, &StudioShell::updatePanelGeometry);
            connect(panel_host_, &QQuickItem::yChanged, this, &StudioShell::updatePanelGeometry);
            connect(panel_host_, &QQuickItem::visibleChanged, this, &StudioShell::updatePanelGeometry);
        }
    }

    void StudioShell::resizeEvent(QResizeEvent* event)
    {
        QWidget::resizeEvent(event);
        updatePanelGeometry();
    }

    void StudioShell::refreshPanel()
    {
        const QString selected_id = controller_ != nullptr ? controller_->selectedId() : QString();
        if(selected_id == panel_tool_id_){
            updatePanelGeometry();
            return;
        }
        panel_tool_id_ = selected_id;
        if(current_panel_ != nullptr){
            current_panel_->deleteLater();
            current_panel_ = nullptr;
        }
        if(current_quick_panel_ != nullptr){
            current_quick_panel_->deleteLater();
            current_quick_panel_ = nullptr;
        }
        if(controller_ == nullptr || panel_host_ == nullptr){
            return;
        }
        QQuickItem* quick_panel = controller_->createSelectedPluginQuickPanel(panel_host_);
        if(quick_panel != nullptr){
            current_quick_panel_ = quick_panel;
            updatePanelGeometry();
            return;
        }
        QWidget* panel = controller_->createSelectedPluginPanel(quick_);
        if(panel == nullptr){
            return;
        }
        panel->setStyleSheet(QStringLiteral(
            "QWidget { background-color: #10161f; color: #d8e2f0; }"
            "QLineEdit { background-color: #0b1017; color: #d8e2f0; border: 1px solid #263042; border-radius: 4px; padding: 2px 4px; }"
            "QLabel { color: #8a97ab; }"
            "QPushButton { background-color: #1c2739; color: #d8e2f0; border: 1px solid #2b394f; border-radius: 4px; padding: 2px 8px; }"));
        current_panel_ = panel;
        updatePanelGeometry();
    }

    void StudioShell::updatePanelGeometry()
    {
        if(panel_host_ == nullptr){
            return;
        }
        const bool host_visible = panel_host_->isVisible();
        if(current_quick_panel_ != nullptr){
            current_quick_panel_->setVisible(host_visible);
            if(host_visible){
                current_quick_panel_->setWidth(panel_host_->width());
                current_quick_panel_->setHeight(panel_host_->height());
            }
            return;
        }
        if(current_panel_ == nullptr){
            return;
        }
        if(!host_visible){
            current_panel_->hide();
            return;
        }
        const QPointF top_left = panel_host_->mapToScene(QPointF(0.0, 0.0));
        current_panel_->setGeometry(QRect(top_left.toPoint(),
            QSize(qRound(panel_host_->width()), qRound(panel_host_->height()))));
        current_panel_->show();
    }

}
