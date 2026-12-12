/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_panel_controller.cpp
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */
#include "image_source_panel_controller.h"
#include "image_source_tool_contract.h"
#include "agile_vision/core/tool.h"

namespace agv::toolbox::image_source {

    ImageSourcePanelController::ImageSourcePanelController(agv::core::Tool* tool, QObject* parent)
        : QObject(parent), tool_(tool)
    {
    }

    QString ImageSourcePanelController::folder() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return QString::fromStdString(tool_->propertyString(kFolder).value_or(std::string()));
    }

    void ImageSourcePanelController::setFolder(const QString& value)
    {
        if(tool_ == nullptr){
            return;
        }
        if(tool_->setPropertyString(kFolder, value.toStdString())){
            emit folderChanged();
        }
    }

    QString ImageSourcePanelController::format() const
    {
        if(tool_ == nullptr){
            return QString();
        }
        return QString::fromStdString(tool_->propertyString(kFormat).value_or(std::string()));
    }

    void ImageSourcePanelController::setFormat(const QString& value)
    {
        if(tool_ == nullptr){
            return;
        }
        if(tool_->setPropertyString(kFormat, value.toStdString())){
            emit formatChanged();
        }
    }

}
