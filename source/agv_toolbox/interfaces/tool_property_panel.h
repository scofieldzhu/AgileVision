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

#include "tool_view_model.h"
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QList>
#include <QSpinBox>
#include <QString>
#include <QVariant>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>
#include <utility>

namespace agv::toolbox {

    /// @brief 通用工具属性面板（纯视图）：只按 ViewModel 提供的字段快照生成编辑器，
    /// 并通过回调把修改交回 ViewModel；不直接依赖 agv::core。
    class ToolPropertyPanel : public QWidget
    {
        Q_OBJECT
    public:
        using FieldChangedHandler = std::function<void(const QString&, const QVariant&)>;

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

        /// @brief 绑定字段快照与写回回调；调用方负责保证字段来源的生命周期长于面板。
        void bindFields(const QList<ToolPropertyFieldView>& fields, FieldChangedHandler on_changed)
        {
            fields_ = fields;
            on_changed_ = std::move(on_changed);
            rebuild();
        }

    private:
        void notifyFieldChanged(const QString& key, const QVariant& value)
        {
            if(on_changed_){
                on_changed_(key, value);
            }
        }

        void rebuild()
        {
            while(form_->count() > 0){
                QLayoutItem* item = form_->takeAt(0);
                if(QWidget* widget = item->widget()){
                    widget->deleteLater();
                }
                delete item;
            }
            for(const ToolPropertyFieldView& field : fields_){
                switch(field.editor){
                    case ToolPropertyFieldView::EditorKind::kInt: {
                        auto* editor = new QSpinBox(this);
                        editor->setRange(-1000000000, 1000000000);
                        editor->setValue(field.value.toInt());
                        connect(editor, &QSpinBox::valueChanged, this, [this, key = field.key](int v){
                            notifyFieldChanged(key, QVariant(v));
                        });
                        form_->addRow(field.label, editor);
                        break;
                    }
                    case ToolPropertyFieldView::EditorKind::kFloat: {
                        auto* editor = new QDoubleSpinBox(this);
                        editor->setRange(-1e9, 1e9);
                        editor->setDecimals(3);
                        editor->setValue(field.value.toDouble());
                        connect(editor, &QDoubleSpinBox::valueChanged, this, [this, key = field.key](double v){
                            notifyFieldChanged(key, QVariant(v));
                        });
                        form_->addRow(field.label, editor);
                        break;
                    }
                    case ToolPropertyFieldView::EditorKind::kBool: {
                        auto* editor = new QCheckBox(this);
                        editor->setChecked(field.value.toBool());
                        connect(editor, &QCheckBox::toggled, this, [this, key = field.key](bool v){
                            notifyFieldChanged(key, QVariant(v));
                        });
                        form_->addRow(field.label, editor);
                        break;
                    }
                    case ToolPropertyFieldView::EditorKind::kString:
                    case ToolPropertyFieldView::EditorKind::kStringList: {
                        auto* editor = new QLineEdit(this);
                        editor->setText(field.value.toString());
                        connect(editor, &QLineEdit::editingFinished, this, [this, key = field.key, editor](){
                            notifyFieldChanged(key, QVariant(editor->text()));
                        });
                        form_->addRow(field.label, editor);
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        QList<ToolPropertyFieldView> fields_;
        FieldChangedHandler on_changed_;
        QFormLayout* form_ = nullptr;
    };

    /// @brief 把 ViewModel 投影为字段快照并绑定写回回调；view_model 所有权转移给 panel。
    inline void BindToolPropertyPanel(ToolPropertyPanel& panel, ToolViewModel* view_model)
    {
        if(view_model == nullptr){
            panel.bindFields(QList<ToolPropertyFieldView>(), ToolPropertyPanel::FieldChangedHandler());
            return;
        }
        view_model->setParent(&panel);
        panel.bindFields(view_model->propertyFields(), [view_model](const QString& key, const QVariant& value){
            view_model->setPropertyField(key, value);
        });
    }

}

#endif
