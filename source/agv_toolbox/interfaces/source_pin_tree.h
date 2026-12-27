/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: source_pin_tree.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __source_pin_tree_h__
#define __source_pin_tree_h__

#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <optional>
#include <string>
#include <vector>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace agv::toolbox {

    /// @brief 数据源树允许的数据类型集合；默认四类标量输入全部开放。
    struct SourcePinTypeFilter
    {
        bool allow_bool = true;
        bool allow_int = true;
        bool allow_float = true;
        bool allow_string = true;
    };

    /// @brief 把 DataType 映射为数据源树节点显示的类型标签（BOOL / INT / FLOAT / STRING）。
    inline QString SourcePinTypeName(agv::core::DataType type)
    {
        switch(type){
            case agv::core::DataType::kBool: return QStringLiteral("BOOL");
            case agv::core::DataType::kInt: return QStringLiteral("INT");
            case agv::core::DataType::kFloat: return QStringLiteral("FLOAT");
            case agv::core::DataType::kString: return QStringLiteral("STRING");
            default: return QStringLiteral("UNKNOWN");
        }
    }

    /// @brief 判断数据类型是否被调用方的过滤条件允许。
    inline bool IsSourceTypeAllowed(agv::core::DataType type, const SourcePinTypeFilter& filter)
    {
        switch(type){
            case agv::core::DataType::kBool: return filter.allow_bool;
            case agv::core::DataType::kInt: return filter.allow_int;
            case agv::core::DataType::kFloat: return filter.allow_float;
            case agv::core::DataType::kString: return filter.allow_string;
            default: return false;
        }
    }

    /// @brief 读取 SourcePin 当前值的展示文本；没有可用值时返回占位符 "--"。
    inline QString SourcePinValueText(const agv::core::SourcePin* source)
    {
        if(source == nullptr){
            return QStringLiteral("--");
        }
        switch(source->spec().data_type){
            case agv::core::DataType::kBool: {
                const std::optional<bool> value = source->dataBuffer().getBoolValue(0);
                return value.has_value() ? (value.value() ? QStringLiteral("1") : QStringLiteral("0")) : QStringLiteral("--");
            }
            case agv::core::DataType::kInt: {
                const std::optional<int> value = source->dataBuffer().getIntValue(0);
                return value.has_value() ? QString::number(value.value()) : QStringLiteral("--");
            }
            case agv::core::DataType::kFloat: {
                const std::optional<float> value = source->dataBuffer().getFloatValue(0);
                return value.has_value() ? QString::number(value.value(), 'g', 6) : QStringLiteral("--");
            }
            case agv::core::DataType::kString: {
                const std::optional<agv::String> value = source->dataBuffer().getStringValueCopy(0);
                return value.has_value() ? QString::fromStdString(value.value()) : QStringLiteral("--");
            }
            default: return QStringLiteral("--");
        }
    }

    /// @brief 判断某个 PinMeta 是否属于可被数据源选择树列出的输出引脚。
    /// 只有其他工具的非 Status SourcePin，且数据类型被 filter 允许时才成立。
    inline bool IsSourcePinMetaSelectable(const agv::core::Tool* self, const agv::core::Tool* owner, const agv::core::PinMeta& pin,
        const SourcePinTypeFilter& filter)
    {
        if(self == nullptr || owner == nullptr || owner == self){
            return false;
        }
        if(pin.direction != agv::core::PinDirection::kOut || pin.key == agv::core::Tool::kStatusPinKey){
            return false;
        }
        return IsSourceTypeAllowed(pin.data_type, filter);
    }

    /// @brief 构建数据源选择树的节点数据：根为当前流程，第二层为同流程其他工具，叶子为符合条件的 SourcePin。
    /// 节点字段：id（唯一节点标识）、label（显示名）、kind（process/tool/pin）、key（仅引脚节点，"工具名.引脚名"）、
    /// type（BOOL/INT/FLOAT/STRING）、value（当前值展示文本）、children（子节点列表）。
    /// 当前工具自身的输出、框架 Status 引脚、非输出引脚以及被 filter 拒绝的类型不会出现在树中；
    /// 没有可选用输出引脚的工具节点也会被省略。没有数据源时返回仅含流程根节点的单元素列表。
    inline QVariantList BuildSourcePinTree(const agv::core::Tool* self, const SourcePinTypeFilter& filter)
    {
        QVariantList roots;
        const agv::core::Process* process = self != nullptr ? self->hostProcess() : nullptr;
        const QString process_alias = process != nullptr ? QString::fromStdString(process->aliasCopy()) : QString();
        const QString process_iid = process != nullptr ? QString::fromStdString(process->iid()) : QString();
        const QString process_label = !process_alias.isEmpty() ? process_alias : process_iid;

        QVariantList tool_nodes;
        if(process != nullptr){
            const std::vector<agv::core::Tool*> siblings = process->toolSnapshot();
            for(agv::core::Tool* sibling : siblings){
                if(sibling == nullptr || sibling == self){
                    continue;
                }
                const agv::core::Tool* owner = sibling;
                const QString owner_name = QString::fromStdString(owner->nameCopy());
                QVariantList pin_nodes;
                for(const agv::core::PinMeta& pin : owner->pinMetadata()){
                    if(!IsSourcePinMetaSelectable(self, owner, pin, filter)){
                        continue;
                    }
                    const agv::core::SourcePin* source = owner->getSourcePin(pin.key);
                    if(source == nullptr){
                        continue;
                    }
                    const QString pin_key = QString::fromStdString(pin.key);
                    const QString reference = owner_name + QLatin1Char('.') + pin_key;
                    QVariantMap pin_node;
                    pin_node.insert(QStringLiteral("id"), QStringLiteral("pin:") + reference);
                    pin_node.insert(QStringLiteral("label"), pin_key);
                    pin_node.insert(QStringLiteral("kind"), QStringLiteral("pin"));
                    pin_node.insert(QStringLiteral("key"), reference);
                    pin_node.insert(QStringLiteral("type"), SourcePinTypeName(pin.data_type));
                    pin_node.insert(QStringLiteral("value"), SourcePinValueText(source));
                    pin_node.insert(QStringLiteral("children"), QVariantList());
                    pin_nodes.append(pin_node);
                }
                if(pin_nodes.isEmpty()){
                    continue;
                }
                QVariantMap tool_node;
                tool_node.insert(QStringLiteral("id"), QStringLiteral("tool:") + owner_name);
                tool_node.insert(QStringLiteral("label"), owner_name);
                tool_node.insert(QStringLiteral("kind"), QStringLiteral("tool"));
                tool_node.insert(QStringLiteral("children"), pin_nodes);
                tool_nodes.append(tool_node);
            }
        }

        QVariantMap root;
        root.insert(QStringLiteral("id"), QStringLiteral("process"));
        root.insert(QStringLiteral("label"), process_label);
        root.insert(QStringLiteral("kind"), QStringLiteral("process"));
        root.insert(QStringLiteral("children"), tool_nodes);
        roots.append(root);
        return roots;
    }

    /// @brief 解析 "工具名.引脚名" 为同流程其他工具的 SourcePin；工具名可含点，故取最后一个点分隔。
    /// 引用非法、指向自身、引脚不存在或数据类型不被 filter 允许时返回 nullptr。
    inline const agv::core::SourcePin* ResolveSourcePinReference(const agv::core::Tool* self, const QString& key,
        const SourcePinTypeFilter& filter)
    {
        if(self == nullptr){
            return nullptr;
        }
        const int split = key.lastIndexOf(QLatin1Char('.'));
        if(split <= 0 || split + 1 >= key.size()){
            return nullptr;
        }
        const agv::core::Process* process = self->hostProcess();
        if(process == nullptr){
            return nullptr;
        }
        agv::core::Tool* owner = process->findTool(key.left(split).toStdString(), false);
        if(owner == nullptr || owner == self){
            return nullptr;
        }
        const agv::core::Tool* const_owner = owner;
        const agv::core::SourcePin* source = const_owner->getSourcePin(key.mid(split + 1).toStdString());
        if(source == nullptr || !IsSourceTypeAllowed(source->spec().data_type, filter)){
            return nullptr;
        }
        return source;
    }

}

#endif
