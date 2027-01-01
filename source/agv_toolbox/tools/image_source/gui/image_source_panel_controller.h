/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_panel_controller.h
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */
#ifndef __agv_toolbox_image_source_panel_controller_h__
#define __agv_toolbox_image_source_panel_controller_h__

#include <QObject>
#include <QString>

namespace agv::toolbox {
    class ToolViewModel;
}

namespace agv::toolbox::image_source {

    /// @brief ImageSourceTool 的面板 ViewModel：把 ToolViewModel 属性映射为 QML 可读写属性。
    /// view_model 所有权转移给控制器（挂为子对象）。
    class ImageSourcePanelController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
        Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY formatChanged)
        Q_PROPERTY(QString toolName READ toolName WRITE setToolName NOTIFY toolNameChanged)
    public:
        QString folder() const;
        void setFolder(const QString& value);
        QString format() const;
        void setFormat(const QString& value);
        QString toolName() const;
        void setToolName(const QString& value);

        explicit ImageSourcePanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent = nullptr);

    signals:
        void folderChanged();
        void formatChanged();
        void toolNameChanged();

    private:
        agv::toolbox::ToolViewModel* view_model_ = nullptr;
    };

}

#endif
