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
#include "tool_view_model.h"

namespace agv::toolbox::image_source {

    ImageSourcePanelController::ImageSourcePanelController(agv::toolbox::ToolViewModel* view_model, QObject* parent)
        : QObject(parent), view_model_(view_model)
    {
        if(view_model_ != nullptr){
            view_model_->setParent(this);
        }
    }

    QString ImageSourcePanelController::folder() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return view_model_->propertyValue(kFolder).toString();
    }

    void ImageSourcePanelController::setFolder(const QString& value)
    {
        if(view_model_ == nullptr){
            return;
        }
        if(view_model_->setPropertyValue(kFolder, value)){
            emit folderChanged();
        }
    }

    QString ImageSourcePanelController::format() const
    {
        if(view_model_ == nullptr){
            return QString();
        }
        return view_model_->propertyValue(kFormat).toString();
    }

    void ImageSourcePanelController::setFormat(const QString& value)
    {
        if(view_model_ == nullptr){
            return;
        }
        if(view_model_->setPropertyValue(kFormat, value)){
            emit formatChanged();
        }
    }

    QString ImageSourcePanelController::toolName() const
    {
        return view_model_ != nullptr ? view_model_->toolName() : QString();
    }

    void ImageSourcePanelController::setToolName(const QString& value)
    {
        if(view_model_ != nullptr){
            view_model_->setToolName(value);
        }
        // 无论接受与否都通知界面回读真值，避免输入框与工具实例名脱节。
        emit toolNameChanged();
    }

}
