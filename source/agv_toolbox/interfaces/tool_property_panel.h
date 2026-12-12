/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool_property_panel.h
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */

#ifndef __tool_property_panel_h__
#define __tool_property_panel_h__

#include "agile_vision/core/tool.h"
#include <QCoreApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>

namespace agv::toolbox {

    /// @brief 通用工具属性面板：按 Tool::propertyMetadata() 自动生成编辑器并读写 Tool::property*；
    /// 跳过 ui.* 画布布局键。所有 toolbox 插件的 GUI 页可复用它，保证「插件页面替换通用属性面板」的规则一致。
    class ToolPropertyPanel : public QWidget
    {
        Q_OBJECT
    public:
        explicit ToolPropertyPanel(QWidget* parent = nullptr)
            : QWidget(parent)
        {
            auto* layout = new QVBoxLayout(this);
            layout->setContentsMargins(12, 12, 12, 12);
            layout->setSpacing(8);
            form_ = new QFormLayout();
            form_->setContentsMargins(0, 0, 0, 0);
            form_->setSpacing(8);
            layout->addLayout(form_);
            layout->addStretch();
        }

        void bindTool(agv::core::Tool* tool)
        {
            tool_ = tool;
            rebuild();
        }

    private:
        void rebuild()
        {
            while(form_->count() > 0){
                QLayoutItem* item = form_->takeAt(0);
                if(QWidget* widget = item->widget()){
                    widget->deleteLater();
                }
                delete item;
            }
            if(tool_ == nullptr){
                return;
            }
            for(const auto& prop : tool_->propertyMetadata()){
                if(prop.key.rfind("ui.", 0) == 0){
                    continue;
                }
                const QString key = QString::fromStdString(prop.key);
                const QString label = QCoreApplication::translate("ToolPropertyPanel", prop.alias.empty() ? prop.key.c_str() : prop.alias.c_str());
                switch(prop.data_type){
                    case agv::core::DataType::kInt: {
                        auto* editor = new QSpinBox(this);
                        editor->setRange(-1000000000, 1000000000);
                        editor->setValue(tool_->propertyInt(prop.key).value_or(0));
                        connect(editor, &QSpinBox::valueChanged, this, [this, key](int v){ tool_->setPropertyInt(key.toStdString(), v); });
                        form_->addRow(label, editor);
                        break;
                    }
                    case agv::core::DataType::kFloat: {
                        auto* editor = new QDoubleSpinBox(this);
                        editor->setRange(-1e9, 1e9);
                        editor->setDecimals(3);
                        editor->setValue(tool_->propertyFloat(prop.key).value_or(0.0f));
                        connect(editor, &QDoubleSpinBox::valueChanged, this, [this, key](double v){
                            tool_->setPropertyFloat(key.toStdString(), static_cast<float>(v));
                        });
                        form_->addRow(label, editor);
                        break;
                    }
                    case agv::core::DataType::kBool: {
                        auto* editor = new QCheckBox(this);
                        editor->setChecked(tool_->propertyBool(prop.key).value_or(false));
                        connect(editor, &QCheckBox::toggled, this, [this, key](bool v){ tool_->setPropertyBool(key.toStdString(), v); });
                        form_->addRow(label, editor);
                        break;
                    }
                    case agv::core::DataType::kString: {
                        auto* editor = new QLineEdit(this);
                        if(prop.array_size == 1){
                            const auto value = tool_->propertyString(prop.key);
                            editor->setText(value.has_value() ? QString::fromStdString(*value) : QString());
                            connect(editor, &QLineEdit::editingFinished, this, [this, key, editor](){
                                tool_->setPropertyString(key.toStdString(), editor->text().toStdString());
                            });
                        }else{
                            QStringList parts;
                            for(const auto& s : tool_->propertyStrings(prop.key)){
                                parts << QString::fromStdString(s);
                            }
                            editor->setText(parts.join(QStringLiteral(";")));
                            connect(editor, &QLineEdit::editingFinished, this, [this, key, editor](){
                                agv::MultiStrings values;
                                for(const QString& part : editor->text().split(QLatin1Char(';'), Qt::SkipEmptyParts)){
                                    values.push_back(part.toStdString());
                                }
                                tool_->setPropertyStrings(key.toStdString(), values);
                            });
                        }
                        form_->addRow(label, editor);
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        agv::core::Tool* tool_ = nullptr;
        QFormLayout* form_ = nullptr;
    };

}

#endif
