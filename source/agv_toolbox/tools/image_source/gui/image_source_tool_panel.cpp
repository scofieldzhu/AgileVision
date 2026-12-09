/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_tool_panel.cpp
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
#include "image_source_tool_panel.h"
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include "agile_vision/core/tool.h"
#include "image_source_tool_contract.h"

using agv::core::Tool;

namespace agv::toolbox::image_source {

    ImageSourceToolPanel::ImageSourceToolPanel(QWidget* parent)
        : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 8, 8, 8);
        layout->setSpacing(6);

        auto* folder_row = new QHBoxLayout();
        folder_row->addWidget(new QLabel(QStringLiteral("Folder"), this));
        folder_edit_ = new QLineEdit(this);
        folder_edit_->setPlaceholderText(QStringLiteral("Select image folder"));
        folder_row->addWidget(folder_edit_, 1);
        auto* browse = new QPushButton(QStringLiteral("..."), this);
        browse->setFixedWidth(32);
        folder_row->addWidget(browse);
        layout->addLayout(folder_row);

        auto* format_row = new QHBoxLayout();
        format_row->addWidget(new QLabel(QStringLiteral("Format"), this));
        format_edit_ = new QLineEdit(this);
        format_edit_->setPlaceholderText(QStringLiteral("*.png;*.jpg"));
        format_row->addWidget(format_edit_, 1);
        layout->addLayout(format_row);
        layout->addStretch();

        connect(browse, &QPushButton::clicked, this, &ImageSourceToolPanel::browseFolder);
        connect(folder_edit_, &QLineEdit::editingFinished, this, [this](){
            if(tool_ != nullptr){
                tool_->setPropertyString(kFolder, folder_edit_->text().toStdString());
            }
        });
        connect(format_edit_, &QLineEdit::editingFinished, this, [this](){
            if(tool_ != nullptr){
                tool_->setPropertyString(kFormat, format_edit_->text().toStdString());
            }
        });
    }

    void ImageSourceToolPanel::bindTool(Tool* tool)
    {
        tool_ = tool;
        refreshFromTool();
    }

    void ImageSourceToolPanel::refreshFromTool()
    {
        if(tool_ == nullptr){
            return;
        }
        const auto folder = tool_->propertyString(kFolder);
        folder_edit_->setText(folder.has_value() ? QString::fromStdString(*folder) : QString());
        const auto format = tool_->propertyString(kFormat);
        format_edit_->setText(format.has_value() ? QString::fromStdString(*format) : QString());
    }

    void ImageSourceToolPanel::browseFolder()
    {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Select image folder"), folder_edit_->text());
        if(dir.isEmpty()){
            return;
        }
        folder_edit_->setText(dir);
        if(tool_ != nullptr){
            tool_->setPropertyString(kFolder, dir.toStdString());
        }
    }

}
