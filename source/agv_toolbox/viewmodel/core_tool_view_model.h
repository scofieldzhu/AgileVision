/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: core_tool_view_model.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __core_tool_view_model_h__
#define __core_tool_view_model_h__

#include "tool_view_model.h"
#include "core_source_pin_adapter.h"
#include "tool_property_adapter.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool.h"
#include <QByteArray>
#include <QStringList>
#include <functional>
#include <optional>
#include <utility>

namespace agv::toolbox {

    namespace details
    {
        /// @brief 按引脚数据类型读取数据缓冲当前值；没有数据时返回无效 QVariant。
        inline QVariant ReadBufferValue(const agv::core::DataBuffer& buffer, agv::core::DataType type)
        {
            switch(type){
                case agv::core::DataType::kBool: {
                    const std::optional<bool> value = buffer.getBoolValue(0);
                    return value.has_value() ? QVariant(value.value()) : QVariant();
                }
                case agv::core::DataType::kInt: {
                    const std::optional<int> value = buffer.getIntValue(0);
                    return value.has_value() ? QVariant(value.value()) : QVariant();
                }
                case agv::core::DataType::kFloat: {
                    const std::optional<float> value = buffer.getFloatValue(0);
                    return value.has_value() ? QVariant(static_cast<double>(value.value())) : QVariant();
                }
                case agv::core::DataType::kString: {
                    const std::optional<agv::String> value = buffer.getStringValueCopy(0);
                    return value.has_value() ? QVariant(QString::fromStdString(value.value())) : QVariant();
                }
                default: return QVariant();
            }
        }

        /// @brief 查找工具属性声明的数据类型；属性不存在返回 kUnk。
        inline agv::core::DataType PropertyDataType(const agv::core::Tool* tool, const std::string& key)
        {
            if(tool == nullptr){
                return agv::core::DataType::kUnk;
            }
            for(const agv::core::PropertyMeta& prop : tool->propertyMetadata()){
                if(prop.key == key){
                    return prop.data_type;
                }
            }
            return agv::core::DataType::kUnk;
        }
    }

    /// @brief ToolViewModel 的领域适配实现：把 agv::core::Tool 的属性、引脚、连接与执行
    /// 投影成界面友好的 Qt 接口，是 View 层访问领域模型的唯一桥梁。
    class CoreToolViewModel final : public ToolViewModel
    {
    public:
        using ToolNameChangedHandler = std::function<void()>;

        explicit CoreToolViewModel(agv::core::Tool* tool, QObject* parent = nullptr,
            ToolNameChangedHandler on_name_changed = {})
            : ToolViewModel(parent), tool_(tool), on_name_changed_(std::move(on_name_changed))
        {
        }

        QString toolIid() const override
        {
            return tool_ != nullptr ? QString::fromStdString(tool_->iid()) : QString();
        }

        QString toolName() const override
        {
            return tool_ != nullptr ? QString::fromStdString(tool_->nameCopy()) : QString();
        }

        bool setToolName(const QString& name) override
        {
            if(tool_ == nullptr){
                return false;
            }
            const QString normalized = name.trimmed();
            if(normalized.isEmpty()){
                return false;
            }
            const QByteArray utf8 = normalized.toUtf8();
            const std::string next_name(utf8.constData(), static_cast<size_t>(utf8.size()));
            if(tool_->nameCopy() == next_name){
                return true;
            }
            if(HasSiblingToolName(next_name)){
                return false;
            }
            tool_->setName(next_name);
            const bool accepted = tool_->nameCopy() == next_name;
            if(accepted && on_name_changed_){
                on_name_changed_();
            }
            return accepted;
        }

        QVariant propertyValue(const QString& key, int index = -1) const override
        {
            if(tool_ == nullptr){
                return QVariant();
            }
            const std::string prop_key = key.toStdString();
            const size_t idx = index < 0 ? 0 : static_cast<size_t>(index);
            const agv::core::DataType type = details::PropertyDataType(tool_, prop_key);
            switch(type){
                case agv::core::DataType::kBool: {
                    const std::optional<bool> value = tool_->propertyBool(prop_key, idx);
                    return value.has_value() ? QVariant(value.value()) : QVariant();
                }
                case agv::core::DataType::kInt: {
                    const std::optional<int> value = tool_->propertyInt(prop_key, idx);
                    return value.has_value() ? QVariant(value.value()) : QVariant();
                }
                case agv::core::DataType::kFloat: {
                    const std::optional<float> value = tool_->propertyFloat(prop_key, idx);
                    return value.has_value() ? QVariant(static_cast<double>(value.value())) : QVariant();
                }
                case agv::core::DataType::kString: {
                    const std::optional<agv::String> value = tool_->propertyString(prop_key, idx);
                    return value.has_value() ? QVariant(QString::fromStdString(value.value())) : QVariant();
                }
                default: return QVariant();
            }
        }

        bool setPropertyValue(const QString& key, const QVariant& value, int index = -1) override
        {
            if(tool_ == nullptr){
                return false;
            }
            const std::string prop_key = key.toStdString();
            if(value.typeId() == QMetaType::QStringList){
                agv::MultiStrings values;
                const QStringList items = value.toStringList();
                values.reserve(static_cast<size_t>(items.size()));
                for(const QString& item : items){
                    values.push_back(item.toStdString());
                }
                return tool_->setPropertyStrings(prop_key, values);
            }
            const size_t idx = index < 0 ? 0 : static_cast<size_t>(index);
            const agv::core::DataType type = details::PropertyDataType(tool_, prop_key);
            switch(type){
                case agv::core::DataType::kBool: return tool_->setPropertyBool(prop_key, value.toBool(), idx);
                case agv::core::DataType::kInt: return tool_->setPropertyInt(prop_key, value.toInt(), idx);
                case agv::core::DataType::kFloat: return tool_->setPropertyFloat(prop_key, static_cast<float>(value.toDouble()), idx);
                case agv::core::DataType::kString: return tool_->setPropertyString(prop_key, value.toString().toStdString(), idx);
                default: return false;
            }
        }

        bool resizeProperty(const QString& key, int size) override
        {
            if(tool_ == nullptr || size < 0){
                return false;
            }
            return tool_->resizeProperty(key.toStdString(), static_cast<size_t>(size));
        }

        int propertySize(const QString& key) const override
        {
            if(tool_ == nullptr){
                return 0;
            }
            return static_cast<int>(tool_->propertySize(key.toStdString()));
        }

        QList<ToolPropertyFieldView> propertyFields() const override
        {
            return CaptureToolPropertyFields(tool_);
        }

        bool setPropertyField(const QString& key, const QVariant& value) override
        {
            if(tool_ == nullptr){
                return false;
            }
            const std::string prop_key = key.toStdString();
            for(const agv::core::PropertyMeta& prop : tool_->propertyMetadata()){
                if(prop.key != prop_key){
                    continue;
                }
                if(prop.data_type == agv::core::DataType::kString && prop.array_size > 1){
                    const QStringList parts = value.toString().split(QLatin1Char(';'), Qt::SkipEmptyParts);
                    return setPropertyValue(key, parts);
                }
                return setPropertyValue(key, value);
            }
            return false;
        }

        agv::uikit::SourcePinTreeSnapshot captureSourceTree() const override
        {
            return CaptureSourcePinTree(tool_);
        }

        bool resolveSourcePin(const QString& reference, const agv::uikit::SourcePinTypeFilter& filter,
            ToolSourcePinRef* out) const override
        {
            if(out != nullptr){
                *out = ToolSourcePinRef();
            }
            if(tool_ == nullptr || out == nullptr){
                return false;
            }
            const agv::core::SourcePin* source = ResolveSourcePinReference(tool_, reference, filter);
            if(source == nullptr){
                return false;
            }
            QString owner_name;
            QString pin_key;
            if(!agv::uikit::ParseSourcePinReference(reference, &owner_name, &pin_key)){
                return false;
            }
            out->owner_name = owner_name;
            out->pin_key = pin_key;
            out->reference = reference;
            out->type = ToSourcePinValueType(source->spec().data_type);
            out->value = details::ReadBufferValue(source->dataBuffer(), source->spec().data_type);
            return true;
        }

        QVariant sourcePinValue(const QString& pin_key) const override
        {
            const agv::core::Tool* tool = tool_;
            const agv::core::SourcePin* pin = tool != nullptr ? tool->getSourcePin(pin_key.toStdString()) : nullptr;
            if(pin == nullptr){
                return QVariant();
            }
            return details::ReadBufferValue(pin->dataBuffer(), pin->spec().data_type);
        }

        bool connectSource(const QString& sink_key, const QString& reference) override
        {
            if(tool_ == nullptr){
                return false;
            }
            const agv::core::SourcePin* source = ResolveSourcePinReference(tool_, reference, agv::uikit::SourcePinTypeFilter{});
            if(source == nullptr){
                return false;
            }
            return tool_->connect(sink_key.toStdString(), const_cast<agv::core::SourcePin*>(source));
        }

        bool disconnectSource(const QString& sink_key) override
        {
            if(tool_ == nullptr){
                return false;
            }
            return tool_->connect(sink_key.toStdString(), nullptr);
        }

        bool isSourceConnected(const QString& sink_key) const override
        {
            const agv::core::SinkPin* pin = ConstSinkPin(sink_key);
            return pin != nullptr && pin->source() != nullptr;
        }

        QString sinkSourceReference(const QString& sink_key) const override
        {
            const agv::core::SinkPin* pin = ConstSinkPin(sink_key);
            if(pin == nullptr || pin->source() == nullptr){
                return QString();
            }
            const agv::core::Tool* owner = pin->source()->owner();
            const QString owner_name = owner != nullptr ? QString::fromStdString(owner->nameCopy()) : QString();
            return owner_name + QLatin1Char('.') + QString::fromStdString(pin->sourceKey());
        }

        QVariant sinkPinValue(const QString& sink_key) const override
        {
            const agv::core::SinkPin* pin = ConstSinkPin(sink_key);
            if(pin == nullptr || pin->source() == nullptr){
                return QVariant();
            }
            return details::ReadBufferValue(pin->dataBuffer(), pin->spec().data_type);
        }

        bool run() override
        {
            return tool_ != nullptr && tool_->run();
        }

    private:
        const agv::core::SinkPin* ConstSinkPin(const QString& sink_key) const
        {
            const agv::core::Tool* tool = tool_;
            return tool != nullptr ? tool->getSinkPin(sink_key.toStdString()) : nullptr;
        }

        /// @brief 同流程内是否已有其他工具使用该名称（名称用于 "工具名.引脚名" 引用解析，不允许重名）。
        bool HasSiblingToolName(const std::string& name) const
        {
            const agv::core::Process* process = tool_ != nullptr ? tool_->hostProcess() : nullptr;
            if(process == nullptr){
                return false;
            }
            for(const agv::core::Tool* sibling : process->toolSnapshot()){
                if(sibling != nullptr && sibling != tool_ && sibling->nameCopy() == name){
                    return true;
                }
            }
            return false;
        }

        agv::core::Tool* tool_ = nullptr;
        ToolNameChangedHandler on_name_changed_;
    };

}

#endif
