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

namespace agv::core {
    class Tool;
}

namespace agv::toolbox::image_source {

    /// @brief ImageSourceTool 的 QML 面板控制器：把工具属性映射为 QML 可读写属性。
    class ImageSourcePanelController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
        Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY formatChanged)
    public:
        QString folder() const;
        void setFolder(const QString& value);
        QString format() const;
        void setFormat(const QString& value);

        explicit ImageSourcePanelController(agv::core::Tool* tool, QObject* parent = nullptr);

    signals:
        void folderChanged();
        void formatChanged();

    private:
        agv::core::Tool* tool_ = nullptr;
    };

}

#endif
