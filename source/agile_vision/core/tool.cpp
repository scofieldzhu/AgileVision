/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool.cpp  
 *   Copyright (c) 2023-2024 scofieldzhu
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

#include "tool.h"
#include "topology_codec.h"
#include "process.h"
#include "procedure.h"
#include "relationship_network.h"
#include "serialization_frame.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"
#include <set>
using namespace agv;

namespace agv::core {

    namespace
    {
        PinMetadata MakePinMetadata(const PinKey& key, PinDirection direction, const PinDesc& desc, bool optional)
        {
            PinMetadata meta;
            meta.key = std::string(key);
            meta.direction = direction;
            meta.data_type = desc.spec.major_type;
            meta.subtype = desc.spec.subtype;
            meta.array_size = desc.spec.arry_size;
            meta.alias = desc.alias;
            meta.deprecated = desc.deprecated;
            meta.optional = optional;
            return meta;
        }
    }

    Tool::Tool(const std::string &iid)
        : iid_(iid)
    {
        addOutputPin(kStatusPinKey, std::make_shared<OutputPin>(DataSpec::SingleInt()));
    }

    Tool::~Tool()
    {
    }

    void Tool::setJoinedProcess(ProcessPtr p)
    {
        joined_process_ = p;
    }

    std::vector<PinMetadata> Tool::pinMetadata() const
    {
        std::vector<PinMetadata> metadata_list;
        metadata_list.reserve(input_pins_.size() + output_pins_.size());
        for(const auto& kv : input_pins_){
            if(kv.second != nullptr){
                metadata_list.push_back(MakePinMetadata(kv.first, PinDirection::kIn, kv.second->desc(), kv.second->optional()));
            }
        }
        for(const auto& kv : output_pins_){
            if(kv.second != nullptr){
                metadata_list.push_back(MakePinMetadata(kv.first, PinDirection::kOut, kv.second->desc(), false));
            }
        }
        return metadata_list;
    }

    std::vector<PropertyMetadata> Tool::propertyMetadata() const
    {
        std::vector<PropertyMetadata> metadata_list;
        metadata_list.reserve(properties_.size());
        for(const auto& kv : properties_){
            if(kv.second == nullptr){
                continue;
            }
            const auto& desc = kv.second->desc();
            PropertyMetadata meta;
            meta.key = std::string(kv.first);
            meta.data_type = desc.spec.major_type;
            meta.subtype = desc.spec.subtype;
            meta.array_size = desc.spec.arry_size;
            meta.alias = desc.alias;
            meta.default_text = desc.default_value.toText();
            metadata_list.push_back(std::move(meta));
        }
        return metadata_list;
    }

    ByteBuffer Tool::serializeToBytes() const
    {
        return TopologyCodec::Write(*this);
    }

    size_t Tool::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return TopologyCodec::Read(buffer, size, *this, nullptr);
    }

    bool Tool::setPinConnection(const PinKey &consume_key, const ProduceInfo &pi)
    {
        sealPinLayout();
        auto consume_pin = getInputPin(consume_key);
        if(consume_pin == nullptr){
            AGV_LOG_ERROR("No such consume key:{} exists!", consume_key);
            return false;
        }
        const auto& old_info = consume_pin->produceInfo();
        if(old_info){
            old_info.pin->detach(consume_pin);
        }
        consume_pin->unbind();
        if(pi.isNull()){ //disconnect pin relationship.
            if(auto* process = joinedProcess(); process != nullptr){
                process->invalidateExecutionPlan();
            }
            return true;
        }
        consume_pin->bind(pi);
        // 在生产者的输出引脚上登记消费者引脚，而非生产者自身
        pi.pin->attach(consume_pin);
        if(auto* process = joinedProcess(); process != nullptr){
            process->invalidateExecutionPlan();
        }
        return true;
    }

    ToolLinkageList Tool::collectPinLinkages() const
    {
        ToolLinkageList linkages;
        for(const auto& kv : input_pins_){
            const auto* input = kv.second.get();
            if(input == nullptr || input->desc().deprecated){
                continue;
            }
            const auto& produce = input->produceInfo();
            ConstToolPtr producer = produce.isNull() ? nullptr : produce.pin->desc().owner;
            if(producer == nullptr){
                continue;
            }
            ToolLinkage linkage;
            linkage.consumer = this;
            linkage.consume_pin_key = kv.first;
            linkage.data_location = produce.data_location;
            linkage.producer = producer;
            for(const auto& producer_kv : producer->output_pins_){
                if(producer_kv.second.get() == produce.pin){
                    linkage.produce_pin_key = producer_kv.first;
                    break;
                }
            }
            linkages.push_back(std::move(linkage));
        }
        return linkages;
    }

    bool Tool::run()
    {
        ExecutionScope scope;
        scope.abort = std::make_shared<AbortToken>();
        return run(scope);
    }

    bool Tool::run(ExecutionScope& scope)
    {
        sealPinLayout();
        auto* status_pin = getOutputPin(kStatusPinKey);
        if(status_pin == nullptr){
            // 帧里的弃用标记可以让 Status 引脚不可见，这里必须防御，否则解引用空指针。
            AGV_LOG_ERROR("Status pin is missing or deprecated, tool:{}", name_);
            return false;
        }
        if(scope.isCancelled() || scope.isExpired()){
            status_pin->mutableDataBuffer().setIntValue(2);
            AGV_LOG_WARN("Tool:{} skipped, execution scope cancelled or expired", name_);
            return false;
        }
        status_pin->mutableDataBuffer().setIntValue(0);
        if(!checkPinDataCompatible()){
            AGV_LOG_ERROR("CheckPinDataCompatible failed!");
            status_pin->mutableDataBuffer().setIntValue(1);
            return false;
        }
        if(!requestOutputData(scope)){
            AGV_LOG_ERROR("RequestOutputData failed!");
            status_pin->mutableDataBuffer().setIntValue(3);
            return false;
        }
        return true;
    }

    const OutputPin* Tool::getOutputPin(const PinKey &key) const
    {
        const auto it = output_pins_.find(key);
        if(it == output_pins_.end() || it->second == nullptr || it->second->desc().deprecated){
            return nullptr;
        }
        return it->second.get();
    }

    const InputPin* Tool::getInputPin(const PinKey &key) const
    {
        const auto it = input_pins_.find(key);
        if(it == input_pins_.end() || it->second == nullptr || it->second->desc().deprecated){
            return nullptr;
        }
        return it->second.get();
    }

    OutputPin* Tool::getOutputPin(const PinKey &key)
    {
        const auto it = output_pins_.find(key);
        if(it == output_pins_.end() || it->second == nullptr || it->second->desc().deprecated){
            return nullptr;
        }
        return it->second.get();
    }

    InputPin* Tool::getInputPin(const PinKey &key) 
    {
        const auto it = input_pins_.find(key);
        if(it == input_pins_.end() || it->second == nullptr || it->second->desc().deprecated){
            return nullptr;
        }
        return it->second.get();
    }

    bool Tool::checkPinDataCompatible() const
    {
        for(const auto& kv : input_pins_){
            const auto* input_pin = kv.second.get();
            if(input_pin == nullptr || input_pin->optional() || input_pin->desc().deprecated){
                continue;
            }
            const auto& produce_info = input_pin->produceInfo();
            if(produce_info.isNull()){
                AGV_LOG_WARN("No producer bind at input pin:{}", kv.first);
                return false;
            }
            const auto& output_spec = produce_info.pin->desc().spec;
            if(!input_pin->desc().spec.compatibleWith(output_spec)){
                AGV_LOG_WARN("Producer pin's data spec is not compatible with consumer pin's:{}", kv.first);
                return false;
            }
        }
        return true;
    }

    void Tool::addInputPin(const PinKey& key, InputPinSPtr pin)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot add input pin:{} , tool:{}", key, name_);
            return;
        }
        if(pin != nullptr && input_pins_.find(key) == input_pins_.end()){
            pin->mutableDesc().owner = this;
            input_pins_[key] = std::move(pin);
            if(auto* process = joinedProcess(); process != nullptr){
                process->invalidateExecutionPlan();
            }
        }
    }

    void Tool::addOutputPin(const PinKey& key, OutputPinSPtr pin)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot add output pin:{} , tool:{}", key, name_);
            return;
        }
        if(pin != nullptr && output_pins_.find(key) == output_pins_.end()){
            pin->mutableDesc().owner = this;
            output_pins_[key] = std::move(pin);
            if(auto* process = joinedProcess(); process != nullptr){
                process->invalidateExecutionPlan();
            }
        }
    }

    bool Tool::declareInputPins(std::span<const PinDecl> pins)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot declare input pins, tool:{}", name_);
            return false;
        }
        std::set<PinKey> batch;
        for(const auto& decl : pins){
            if(decl.key.empty()){
                AGV_LOG_ERROR("Empty input pin key, tool:{}", name_);
                return false;
            }
            if(!batch.insert(decl.key).second || input_pins_.find(decl.key) != input_pins_.end()){
                AGV_LOG_ERROR("Duplicate input pin:{} , tool:{}", decl.key, name_);
                return false;
            }
            if(output_pins_.find(decl.key) != output_pins_.end()){
                AGV_LOG_ERROR("Input pin:{} conflicts with an output pin, tool:{}", decl.key, name_);
                return false;
            }
        }
        // 整批校验通过后再写入，避免留下半批布局。
        for(const auto& decl : pins){
            auto pin = std::make_shared<InputPin>(decl.spec, decl.optional);
            pin->mutableDesc().alias = decl.alias;
            pin->mutableDesc().deprecated = decl.deprecated;
            addInputPin(decl.key, std::move(pin));
        }
        return true;
    }

    bool Tool::declareOutputPins(std::span<const PinDecl> pins)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot declare output pins, tool:{}", name_);
            return false;
        }
        std::set<PinKey> batch;
        for(const auto& decl : pins){
            if(decl.key.empty()){
                AGV_LOG_ERROR("Empty output pin key, tool:{}", name_);
                return false;
            }
            if(!batch.insert(decl.key).second || output_pins_.find(decl.key) != output_pins_.end()){
                AGV_LOG_ERROR("Duplicate output pin:{} , tool:{}", decl.key, name_);
                return false;
            }
            if(input_pins_.find(decl.key) != input_pins_.end()){
                AGV_LOG_ERROR("Output pin:{} conflicts with an input pin, tool:{}", decl.key, name_);
                return false;
            }
        }
        for(const auto& decl : pins){
            auto pin = std::make_shared<OutputPin>(decl.spec);
            pin->mutableDesc().alias = decl.alias;
            pin->mutableDesc().deprecated = decl.deprecated;
            addOutputPin(decl.key, std::move(pin));
        }
        return true;
    }

    bool Tool::declareInputPins(std::initializer_list<PinDecl> pins)
    {
        return declareInputPins(std::span<const PinDecl>(pins.begin(), pins.size()));
    }

    bool Tool::declareOutputPins(std::initializer_list<PinDecl> pins)
    {
        return declareOutputPins(std::span<const PinDecl>(pins.begin(), pins.size()));
    }

    void Tool::sealPinLayout()
    {
        layout_sealed_ = true;
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias)
    {
        return declareProperty(key, spec, alias, PropertyValue());
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, int default_value)
    {
        return declareProperty(key, spec, alias, PropertyValue::Int(default_value));
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, float default_value)
    {
        return declareProperty(key, spec, alias, PropertyValue::Float(default_value));
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, const String &default_value)
    {
        return declareProperty(key, spec, alias, PropertyValue::Str(default_value));
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, const PropertyValue &default_value)
    {
        if(key.empty() || properties_.find(key) != properties_.end()){
            AGV_LOG_WARN("Property:{} is empty or already declared, tool:{}", key, name_);
            return false;
        }
        auto property = std::make_unique<ToolProperty>(spec);
        property->mutableDesc().alias = alias;
        property->mutableDesc().default_value = default_value;
        if(!default_value.isNull()){
            // 默认值只支持定长标量：数组的初值长度由使用者自己 resize。
            if(!spec.isStaticArray()){
                AGV_LOG_WARN("Property:{} is an array, default value is ignored, tool:{}", key, name_);
            }else{
                auto& buffer = property->mutableDataBuffer();
                if(default_value.type == DataType::kInt && spec.major_type == DataType::kInt){
                    buffer.setIntValue(default_value.int_value);
                }else if(default_value.type == DataType::kFloat && spec.major_type == DataType::kFloat){
                    buffer.setFloatValue(default_value.float_value);
                }else if(default_value.type == DataType::kString && spec.major_type == DataType::kString){
                    buffer.setStringValue(default_value.string_value.c_str());
                }else if(default_value.type == DataType::kBytes && spec.major_type == DataType::kBytes && !default_value.bytes_value.empty()){
                    buffer.setBytesValue(default_value.bytes_value.data(), default_value.bytes_value.size());
                }else{
                    AGV_LOG_WARN("Property:{} default value type mismatches spec, tool:{}", key, name_);
                }
            }
        }
        properties_[key] = std::move(property);
        return true;
    }

    void Tool::setPropertyValidator(PropertyValidator validator)
    {
        property_validator_ = std::move(validator);
    }

    void Tool::setPropertyChangedHandler(PropertyChangedHandler handler)
    {
        property_changed_handler_ = std::move(handler);
    }

    bool Tool::validatePropertyValue(const PinKey &key, const PropertyValue &value) const
    {
        return !property_validator_ || property_validator_(key, value);
    }

    void Tool::notifyPropertyChanged(const PinKey &key)
    {
        if(property_changed_handler_){
            property_changed_handler_(key);
        }
    }

    ToolProperty* Tool::findProperty(const PinKey &key)
    {
        const auto it = properties_.find(key);
        return it != properties_.end() ? it->second.get() : nullptr;
    }

    const ToolProperty* Tool::findProperty(const PinKey &key) const
    {
        const auto it = properties_.find(key);
        return it != properties_.end() ? it->second.get() : nullptr;
    }

    bool Tool::hasProperty(const PinKey &key) const
    {
        return properties_.find(key) != properties_.end();
    }

    const PropertyDesc* Tool::propertyDesc(const PinKey &key) const
    {
        const auto* property = findProperty(key);
        return property != nullptr ? &property->desc() : nullptr;
    }

    size_t Tool::propertySize(const PinKey &key) const
    {
        const auto* property = findProperty(key);
        return property != nullptr ? property->dataBuffer().valueSize() : 0;
    }

    std::optional<int> Tool::propertyInt(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        return property->dataBuffer().getIntValue(idx);
    }

    std::optional<float> Tool::propertyFloat(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        return property->dataBuffer().getFloatValue(idx);
    }

    std::optional<String> Tool::propertyString(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        const char* value = property->dataBuffer().getStringValue(idx);
        if(value == nullptr){
            return std::nullopt;
        }
        return String(value);
    }

    MultiString Tool::propertyStrings(const PinKey &key) const
    {
        const auto* property = findProperty(key);
        return property != nullptr ? property->dataBuffer().getAllStringValues() : MultiString();
    }

    bool Tool::setPropertyInt(const PinKey &key, int v, size_t idx)
    {
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.major_type != DataType::kInt){
            AGV_LOG_WARN("Property:{} is not declared as int, tool:{}", key, name_);
            return false;
        }
        if(idx >= property->dataBuffer().valueSize()){
            AGV_LOG_ERROR("Property:{} index:{} out of range, size:{}, tool:{}", key, idx, property->dataBuffer().valueSize(), name_);
            return false;
        }
        if(!validatePropertyValue(key, PropertyValue::Int(v))){
            AGV_LOG_WARN("Property:{} rejected value:{}, tool:{}", key, v, name_);
            return false;
        }
        property->mutableDataBuffer().setIntValue(v, idx);
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyFloat(const PinKey &key, float v, size_t idx)
    {
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.major_type != DataType::kFloat){
            AGV_LOG_WARN("Property:{} is not declared as float, tool:{}", key, name_);
            return false;
        }
        if(idx >= property->dataBuffer().valueSize()){
            AGV_LOG_ERROR("Property:{} index:{} out of range, size:{}, tool:{}", key, idx, property->dataBuffer().valueSize(), name_);
            return false;
        }
        if(!validatePropertyValue(key, PropertyValue::Float(v))){
            AGV_LOG_WARN("Property:{} rejected value:{}, tool:{}", key, v, name_);
            return false;
        }
        property->mutableDataBuffer().setFloatValue(v, idx);
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyString(const PinKey &key, const String &v, size_t idx)
    {
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.major_type != DataType::kString){
            AGV_LOG_WARN("Property:{} is not declared as string, tool:{}", key, name_);
            return false;
        }
        if(idx >= property->dataBuffer().valueSize()){
            AGV_LOG_ERROR("Property:{} index:{} out of range, size:{}, tool:{}", key, idx, property->dataBuffer().valueSize(), name_);
            return false;
        }
        if(!validatePropertyValue(key, PropertyValue::Str(v))){
            AGV_LOG_WARN("Property:{} rejected string value, tool:{}", key, name_);
            return false;
        }
        property->mutableDataBuffer().setStringValue(v.c_str(), idx);
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyStrings(const PinKey &key, const MultiString &values)
    {
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.major_type != DataType::kString){
            AGV_LOG_WARN("Property:{} is not declared as string array, tool:{}", key, name_);
            return false;
        }
        for(const auto& value : values){
            if(!validatePropertyValue(key, PropertyValue::Str(value))){
                AGV_LOG_WARN("Property:{} rejected one of the string values, tool:{}", key, name_);
                return false;
            }
        }
        auto& buffer = property->mutableDataBuffer();
        if(buffer.isDynamicSize() && !buffer.resize(values.size())){
            return false;
        }
        if(values.size() > buffer.valueSize()){
            AGV_LOG_ERROR("Property:{} holds {} value(s) but {} provided, tool:{}", key, buffer.valueSize(), values.size(), name_);
            return false;
        }
        buffer.setStringValue(values);
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::resizeProperty(const PinKey &key, size_t size)
    {
        auto* property = findProperty(key);
        if(property == nullptr){
            AGV_LOG_WARN("Property:{} is not declared, tool:{}", key, name_);
            return false;
        }
        if(!property->mutableDataBuffer().resize(size)){
            return false;
        }
        notifyPropertyChanged(key);
        return true;
    }

    std::optional<ByteBuffer> Tool::propertyBytes(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        return property->dataBuffer().getBytesValue(idx);
    }

    bool Tool::setPropertyBytes(const PinKey &key, const ByteBuffer &value, size_t idx)
    {
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.major_type != DataType::kBytes){
            AGV_LOG_WARN("Property:{} is not declared as bytes, tool:{}", key, name_);
            return false;
        }
        if(idx >= property->dataBuffer().valueSize()){
            AGV_LOG_ERROR("Property:{} index:{} out of range, size:{}, tool:{}", key, idx, property->dataBuffer().valueSize(), name_);
            return false;
        }
        if(!validatePropertyValue(key, PropertyValue::Bytes(value))){
            AGV_LOG_WARN("Property:{} rejected bytes payload, tool:{}", key, name_);
            return false;
        }
        property->mutableDataBuffer().setBytesValue(value.data(), value.size(), idx);
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::resetProperty(const PinKey &key)
    {
        auto* property = findProperty(key);
        if(property == nullptr){
            AGV_LOG_WARN("Property:{} is not declared, tool:{}", key, name_);
            return false;
        }
        auto& buffer = property->mutableDataBuffer();
        if(buffer.isDynamicSize()){
            if(!buffer.resize(0)){
                return false;
            }
            notifyPropertyChanged(key);
            return true;
        }
        const auto& default_value = property->desc().default_value;
        if(default_value.isNull()){
            return false;
        }
        if(default_value.type == DataType::kInt && property->desc().spec.major_type == DataType::kInt){
            buffer.setIntValue(default_value.int_value);
        }else if(default_value.type == DataType::kFloat && property->desc().spec.major_type == DataType::kFloat){
            buffer.setFloatValue(default_value.float_value);
        }else if(default_value.type == DataType::kString && property->desc().spec.major_type == DataType::kString){
            buffer.setStringValue(default_value.string_value.c_str());
        }else if(default_value.type == DataType::kBytes && property->desc().spec.major_type == DataType::kBytes){
            buffer.setBytesValue(default_value.bytes_value.data(), default_value.bytes_value.size());
        }else{
            AGV_LOG_WARN("Property:{} default value mismatches declared type, tool:{}", key, name_);
            return false;
        }
        notifyPropertyChanged(key);
        return true;
    }

    void Tool::autoCreateProcesManager()
    {
        if(child_process_manager_ == nullptr){
            child_process_manager_ = std::make_unique<ProcessManager>(this);
        }
    }

    Tool* Tool::clone()const
    {
        // 默认不支持克隆：基类无法通用复制派生行为与引脚连接，由需要的派生类重写。
        return nullptr;
    }

}
