/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: tool_property_adapter.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __tool_property_adapter_h__
#define __tool_property_adapter_h__

#include "tool_view_model.h"
#include "agile_vision/core/tool.h"
#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace agv::toolbox {

    /// @brief 把工具属性元数据投影为属性面板字段快照（跳过 ui.* 画布布局键）。
    inline QList<ToolPropertyFieldView> CaptureToolPropertyFields(const agv::core::Tool* tool)
    {
        QList<ToolPropertyFieldView> fields;
        if(tool == nullptr){
            return fields;
        }
        for(const agv::core::PropertyMeta& prop : tool->propertyMetadata()){
            if(prop.key.rfind("ui.", 0) == 0){
                continue;
            }
            ToolPropertyFieldView field;
            field.key = QString::fromStdString(prop.key);
            const char* label_source = prop.alias.empty() ? prop.key.c_str() : prop.alias.c_str();
            field.label = QCoreApplication::translate("ToolPropertyPanel", label_source);
            switch(prop.data_type){
                case agv::core::DataType::kInt:
                    field.editor = ToolPropertyFieldView::EditorKind::kInt;
                    field.value = tool->propertyInt(prop.key).value_or(0);
                    break;
                case agv::core::DataType::kFloat:
                    field.editor = ToolPropertyFieldView::EditorKind::kFloat;
                    field.value = static_cast<double>(tool->propertyFloat(prop.key).value_or(0.0f));
                    break;
                case agv::core::DataType::kBool:
                    field.editor = ToolPropertyFieldView::EditorKind::kBool;
                    field.value = tool->propertyBool(prop.key).value_or(false);
                    break;
                case agv::core::DataType::kString: {
                    if(prop.array_size == 1){
                        field.editor = ToolPropertyFieldView::EditorKind::kString;
                        const auto value = tool->propertyString(prop.key);
                        field.value = value.has_value() ? QString::fromStdString(*value) : QString();
                    }else{
                        field.editor = ToolPropertyFieldView::EditorKind::kStringList;
                        QStringList parts;
                        for(const auto& item : tool->propertyStrings(prop.key)){
                            parts << QString::fromStdString(item);
                        }
                        field.value = parts.join(QStringLiteral(";"));
                    }
                    break;
                }
                default:
                    continue;
            }
            fields.append(field);
        }
        return fields;
    }

}

#endif
