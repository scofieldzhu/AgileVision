/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: core_source_pin_adapter.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __core_source_pin_adapter_h__
#define __core_source_pin_adapter_h__

#include "agv_uikit/source_pin_tree.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <optional>
#include <QString>

namespace agv::toolbox {

    /// @brief 把领域层的 DataType 映射为 UI 展示层的数据类型。
    inline agv::uikit::SourcePinValueType ToSourcePinValueType(agv::core::DataType type)
    {
        switch(type){
            case agv::core::DataType::kBool: return agv::uikit::SourcePinValueType::kBool;
            case agv::core::DataType::kInt: return agv::uikit::SourcePinValueType::kInt;
            case agv::core::DataType::kFloat: return agv::uikit::SourcePinValueType::kFloat;
            case agv::core::DataType::kString: return agv::uikit::SourcePinValueType::kString;
            case agv::core::DataType::kImage: return agv::uikit::SourcePinValueType::kImage;
            case agv::core::DataType::kBytes: return agv::uikit::SourcePinValueType::kBytes;
            default: return agv::uikit::SourcePinValueType::kUnknown;
        }
    }

    /// @brief 读取 SourcePin 当前值的展示文本；没有可用值时返回占位符 "--"。
    inline QString SourcePinValueText(const agv::core::SourcePin* source)
    {
        if(source == nullptr){
            return agv::uikit::SourcePinEmptyValueText();
        }
        switch(source->spec().data_type){
            case agv::core::DataType::kBool: {
                const std::optional<bool> value = source->dataBuffer().getBoolValue(0);
                return value.has_value() ? (value.value() ? QStringLiteral("1") : QStringLiteral("0"))
                    : agv::uikit::SourcePinEmptyValueText();
            }
            case agv::core::DataType::kInt: {
                const std::optional<int> value = source->dataBuffer().getIntValue(0);
                return value.has_value() ? QString::number(value.value()) : agv::uikit::SourcePinEmptyValueText();
            }
            case agv::core::DataType::kFloat: {
                const std::optional<float> value = source->dataBuffer().getFloatValue(0);
                return value.has_value() ? QString::number(value.value(), 'g', 6) : agv::uikit::SourcePinEmptyValueText();
            }
            case agv::core::DataType::kString: {
                const std::optional<agv::String> value = source->dataBuffer().getStringValueCopy(0);
                return value.has_value() ? QString::fromStdString(value.value()) : agv::uikit::SourcePinEmptyValueText();
            }
            default: return agv::uikit::SourcePinEmptyValueText();
        }
    }

    /// @brief 把流程内工具的输出引脚投影为纯 UI 数据源树快照。
    /// exclude 非空时排除该工具（工具面板传入自身）；自动排除框架 Status 引脚与非输出引脚。
    /// 类型过滤与空工具裁剪由 UI 层的 BuildSourcePinTree 完成。
    inline agv::uikit::SourcePinTreeSnapshot CaptureProcessSourcePinTree(const agv::core::Process* process,
        const agv::core::Tool* exclude = nullptr)
    {
        agv::uikit::SourcePinTreeSnapshot snapshot;
        if(process == nullptr){
            return snapshot;
        }
        const QString process_alias = QString::fromStdString(process->aliasCopy());
        const QString process_iid = QString::fromStdString(process->iid());
        snapshot.process_label = process_alias.isEmpty() ? process_iid : process_alias;
        for(agv::core::Tool* sibling : process->toolSnapshot()){
            if(sibling == nullptr || sibling == exclude){
                continue;
            }
            const agv::core::Tool* owner = sibling;
            agv::uikit::SourcePinToolItem tool_item;
            tool_item.name = QString::fromStdString(owner->nameCopy());
            for(const agv::core::PinMeta& pin : owner->pinMetadata()){
                if(pin.direction != agv::core::PinDirection::kOut || pin.key == agv::core::Tool::kStatusPinKey){
                    continue;
                }
                const agv::core::SourcePin* source = owner->getSourcePin(pin.key);
                if(source == nullptr){
                    continue;
                }
                agv::uikit::SourcePinItem pin_item;
                pin_item.label = QString::fromStdString(pin.key);
                pin_item.key = agv::uikit::MakeSourcePinReference(tool_item.name, pin_item.label);
                pin_item.type = ToSourcePinValueType(pin.data_type);
                pin_item.value_text = SourcePinValueText(source);
                tool_item.pins.append(pin_item);
            }
            snapshot.tools.append(tool_item);
        }
        return snapshot;
    }

    /// @brief 把本工具所在流程的同流程其他工具输出引脚投影为纯 UI 数据源树快照。
    inline agv::uikit::SourcePinTreeSnapshot CaptureSourcePinTree(const agv::core::Tool* self)
    {
        if(self == nullptr){
            return agv::uikit::SourcePinTreeSnapshot{};
        }
        return CaptureProcessSourcePinTree(self->hostProcess(), self);
    }

    /// @brief 在流程内解析 "工具名.引脚名" 为 SourcePin（可排除指定工具）。
    /// 引用非法、命中排除工具、引脚不存在、Status 引脚或数据类型不被 filter 允许时返回 nullptr。
    inline const agv::core::SourcePin* ResolveProcessSourcePinReference(const agv::core::Process* process,
        const QString& key, const agv::uikit::SourcePinTypeFilter& filter, const agv::core::Tool* exclude = nullptr)
    {
        if(process == nullptr){
            return nullptr;
        }
        QString owner_name;
        QString pin_key;
        if(!agv::uikit::ParseSourcePinReference(key, &owner_name, &pin_key)){
            return nullptr;
        }
        if(pin_key.toStdString() == agv::core::Tool::kStatusPinKey){
            return nullptr;
        }
        const agv::core::Tool* owner = process->findTool(owner_name.toStdString(), false);
        if(owner == nullptr || owner == exclude){
            return nullptr;
        }
        const agv::core::SourcePin* source = owner->getSourcePin(pin_key.toStdString());
        if(source == nullptr || !agv::uikit::IsSourceTypeAllowed(ToSourcePinValueType(source->spec().data_type), filter)){
            return nullptr;
        }
        return source;
    }

    /// @brief 解析 "工具名.引脚名" 为同流程其他工具的 SourcePin。
    /// 引用非法、指向自身、引脚不存在或数据类型不被 filter 允许时返回 nullptr。
    inline const agv::core::SourcePin* ResolveSourcePinReference(const agv::core::Tool* self, const QString& key,
        const agv::uikit::SourcePinTypeFilter& filter)
    {
        if(self == nullptr){
            return nullptr;
        }
        return ResolveProcessSourcePinReference(self->hostProcess(), key, filter, self);
    }

}

#endif
