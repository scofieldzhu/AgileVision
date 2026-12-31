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

#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace agv::uikit {

    /// @brief 数据源树节点展示的数据类型（纯 UI 类型，与领域层 DataType 解耦）。
    enum class SourcePinValueType
    {
        kBool,
        kInt,
        kFloat,
        kString,
        kImage,
        kBytes,
        kUnknown
    };

    /// @brief 数据源树允许展示的数据类型集合；默认四类标量输入全部开放。
    struct SourcePinTypeFilter
    {
        bool allow_bool = true;
        bool allow_int = true;
        bool allow_float = true;
        bool allow_string = true;
    };

    /// @brief 单个数据源引脚在界面层的只读展示快照；由 ViewModel 适配器从领域输出引脚投影而来。
    struct SourcePinItem
    {
        QString key;
        QString label;
        SourcePinValueType type = SourcePinValueType::kUnknown;
        QString value_text;
    };

    /// @brief 一个上游工具及其符合条件的输出引脚快照。
    struct SourcePinToolItem
    {
        QString name;
        QList<SourcePinItem> pins;
    };

    /// @brief 数据源树的纯 UI 快照模型：根节点显示名 + 同流程其他工具的输出引脚。
    struct SourcePinTreeSnapshot
    {
        QString process_label;
        QList<SourcePinToolItem> tools;
    };

    /// @brief UI 空值占位文本。
    inline QString SourcePinEmptyValueText()
    {
        return QStringLiteral("--");
    }

    /// @brief 把 UI 数据类型映射为数据源树节点显示的类型标签（BOOL / INT / FLOAT / STRING 等）。
    inline QString SourcePinTypeLabel(SourcePinValueType type)
    {
        switch(type){
            case SourcePinValueType::kBool: return QStringLiteral("BOOL");
            case SourcePinValueType::kInt: return QStringLiteral("INT");
            case SourcePinValueType::kFloat: return QStringLiteral("FLOAT");
            case SourcePinValueType::kString: return QStringLiteral("STRING");
            case SourcePinValueType::kImage: return QStringLiteral("IMAGE");
            case SourcePinValueType::kBytes: return QStringLiteral("BYTES");
            default: return QStringLiteral("UNKNOWN");
        }
    }

    /// @brief 判断 UI 数据类型是否被调用方的过滤条件允许。
    inline bool IsSourceTypeAllowed(SourcePinValueType type, const SourcePinTypeFilter& filter)
    {
        switch(type){
            case SourcePinValueType::kBool: return filter.allow_bool;
            case SourcePinValueType::kInt: return filter.allow_int;
            case SourcePinValueType::kFloat: return filter.allow_float;
            case SourcePinValueType::kString: return filter.allow_string;
            default: return false;
        }
    }

    /// @brief 拼装数据源引用文本 "工具名.引脚名"。
    inline QString MakeSourcePinReference(const QString& owner_name, const QString& pin_key)
    {
        return owner_name + QLatin1Char('.') + pin_key;
    }

    /// @brief 解析 "工具名.引脚名"；工具名可含点，故取最后一个点分隔。
    /// 引用非法时返回 false，并保持出参不变。
    inline bool ParseSourcePinReference(const QString& reference, QString* owner_name, QString* pin_key)
    {
        const int split = reference.lastIndexOf(QLatin1Char('.'));
        if(split <= 0 || split + 1 >= reference.size()){
            return false;
        }
        if(owner_name != nullptr){
            *owner_name = reference.left(split);
        }
        if(pin_key != nullptr){
            *pin_key = reference.mid(split + 1);
        }
        return true;
    }

    /// @brief 构建数据源选择树的节点数据：根为当前流程，第二层为同流程其他工具，叶子为符合条件的输出引脚。
    /// 节点字段：id（唯一节点标识）、label（显示名）、kind（process/tool/pin）、key（仅引脚节点，"工具名.引脚名"）、
    /// type（BOOL/INT/FLOAT/STRING 等）、value（当前值展示文本）、children（子节点列表）。
    /// 被 filter 拒绝的类型不会出现在树中；没有可选用输出引脚的工具节点也会被省略。
    /// 没有可选用数据时返回仅含流程根节点的单元素列表。
    inline QVariantList BuildSourcePinTree(const SourcePinTreeSnapshot& snapshot, const SourcePinTypeFilter& filter)
    {
        QVariantList tool_nodes;
        for(const SourcePinToolItem& tool_item : snapshot.tools){
            QVariantList pin_nodes;
            for(const SourcePinItem& pin_item : tool_item.pins){
                if(!IsSourceTypeAllowed(pin_item.type, filter)){
                    continue;
                }
                const QString reference = pin_item.key.isEmpty() ? MakeSourcePinReference(tool_item.name, pin_item.label) : pin_item.key;
                const QString value_text = pin_item.value_text.isEmpty() ? SourcePinEmptyValueText() : pin_item.value_text;
                QVariantMap pin_node;
                pin_node.insert(QStringLiteral("id"), QStringLiteral("pin:") + reference);
                pin_node.insert(QStringLiteral("label"), pin_item.label);
                pin_node.insert(QStringLiteral("kind"), QStringLiteral("pin"));
                pin_node.insert(QStringLiteral("key"), reference);
                pin_node.insert(QStringLiteral("type"), SourcePinTypeLabel(pin_item.type));
                pin_node.insert(QStringLiteral("value"), value_text);
                pin_node.insert(QStringLiteral("children"), QVariantList());
                pin_nodes.append(pin_node);
            }
            if(pin_nodes.isEmpty()){
                continue;
            }
            QVariantMap tool_node;
            tool_node.insert(QStringLiteral("id"), QStringLiteral("tool:") + tool_item.name);
            tool_node.insert(QStringLiteral("label"), tool_item.name);
            tool_node.insert(QStringLiteral("kind"), QStringLiteral("tool"));
            tool_node.insert(QStringLiteral("children"), pin_nodes);
            tool_nodes.append(tool_node);
        }

        QVariantMap root;
        root.insert(QStringLiteral("id"), QStringLiteral("process"));
        root.insert(QStringLiteral("label"), snapshot.process_label);
        root.insert(QStringLiteral("kind"), QStringLiteral("process"));
        root.insert(QStringLiteral("children"), tool_nodes);
        QVariantList roots;
        roots.append(root);
        return roots;
    }

}

#endif
