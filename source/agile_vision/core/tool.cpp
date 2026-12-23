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
#include "relationship_network.h"
#include "serialization_frame.h"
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
            meta.data_type = desc.spec.data_type;
            meta.array_size = desc.spec.arry_size;
            meta.alias = desc.alias;
            meta.optional = optional;
            return meta;
        }
    }

    Tool::Tool(const std::string &iid)
        : iid_(iid)
    {
        // Status 引脚是框架内置输出；别名与插件静态元数据保持一致。
        auto status_pin = std::make_shared<SourcePin>(DataSpec::SingleInt());
        status_pin->mutableDesc().alias = "Status";
        addSourcePin(kStatusPinKey, std::move(status_pin));
    }

    Tool::~Tool()
    {
    }

    void Tool::setHostProcess(ProcessPtr p)
    {
        host_process_ = p;
    }

    bool Tool::acquireConfigurationLock(std::unique_lock<std::recursive_mutex>& lock)const
    {
        const auto* process = host_process_;
        if(process == nullptr){
            return true;
        }
        // 与 Process::execute 在同一把结构锁下检查执行状态，避免“检查通过→执行启动→写入”的竞态。
        lock = std::unique_lock<std::recursive_mutex>(process->structure_mutex_);
        if(process->isExecuting()){
            AGV_LOG_WARN("Tool:{} is in a running process, configuration change rejected", name_);
            return false;
        }
        return true;
    }

    void Tool::setName(const String& str)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return;
        }
        name_ = str;
    }

    String Tool::nameCopy() const
    {
        const auto* process = host_process_;
        if(process == nullptr){
            return name_;
        }
        std::lock_guard<std::recursive_mutex> lk(process->structure_mutex_);
        return name_;
    }

    std::vector<PinMetadata> Tool::pinMetadata() const
    {
        std::vector<PinMetadata> metadata_list;
        metadata_list.reserve(sink_pins_.size() + source_pins_.size());
        for(const auto& kv : sink_pins_){
            if(kv.second != nullptr){
                metadata_list.push_back(MakePinMetadata(kv.first, PinDirection::kIn, kv.second->desc(), kv.second->optional()));
            }
        }
        for(const auto& kv : source_pins_){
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
            meta.data_type = desc.spec.data_type;
            meta.array_size = desc.spec.arry_size;
            meta.alias = desc.alias;
            meta.editor_hint = desc.editor_hint;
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

    bool Tool::connect(const PinKey &sink_key, SourcePin* source)
    {
        // 与进程结构编辑/整树序列化互斥：连接变更在宿主结构锁内完成，并在锁内复查执行状态。
        std::unique_lock<std::recursive_mutex> structure_lock;
        if(!acquireConfigurationLock(structure_lock)){
            return false;
        }
        auto* process = hostProcess();
        sealPinLayout();
        auto* sink_pin = getSinkPin(sink_key);
        if(sink_pin == nullptr){
            AGV_LOG_ERROR("No such sink key:{} exists!", sink_key);
            return false;
        }
        if(source == nullptr){ // disconnect pin relationship.
            sink_pin->unbind();
            if(process != nullptr){
                process->invalidateExecutionPlan();
            }
            return true;
        }
        // 源引脚必须归属于某个工具，key 才能被唯一确定（Pin 布局封闭后映射稳定）。
        Tool* owner = source->desc().owner;
        if(owner != nullptr && process != nullptr && owner->hostProcess() != nullptr && owner->hostProcess() != process){
            AGV_LOG_ERROR("Cross-process pin connection is not supported: sink tool:{} source tool:{}", name_, owner->nameCopy());
            return false;
        }
        PinKey source_key = owner ? owner->getSourcePinKey(source) : "";
        if(source_key.empty()){
            AGV_LOG_ERROR("Source pin is not registered by any tool, sink:{}", sink_key);
            return false;
        }
        // 连接前先做数据规格兼容校验：不兼容直接拒绝，且保留既有绑定（先校验、后改绑定）。
        if(!sink_pin->desc().spec.compatibleWith(source->desc().spec)){
            AGV_LOG_ERROR("Source pin's data spec is not compatible with sink pin:{}", sink_key);
            return false;
        }
        // 绑定与反向登记由 SinkPin 自己维护，避免两处状态不一致。
        sink_pin->bind(source, source_key);
        if(process != nullptr){
            process->invalidateExecutionPlan();
        }
        return true;
    }

    ToolLinkageList Tool::collectSinkLinkages() const
    {
        ToolLinkageList linkages;
        for(const auto& kv : sink_pins_){
            const auto* input = kv.second.get();
            if(input == nullptr){
                continue;
            }
            const auto* source_pin = input->source();
            if(source_pin == nullptr){
                continue;
            }
            ToolLinkage linkage;
            linkage.sink = this;
            linkage.sink_key = kv.first;
            linkage.source = source_pin->desc().owner;
            linkage.source_key = input->sourceKey();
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
        auto* status_pin = getSourcePin(kStatusPinKey);
        if(status_pin == nullptr){
            // 帧里的弃用标记可以让 Status 引脚不可见，这里必须防御，否则解引用空指针。
            AGV_LOG_ERROR("Status pin is missing, tool:{}", name_);
            return false;
        }
        if(scope.isCancelled() || scope.isExpired()){
            status_pin->mutableDataBuffer().setIntValue(static_cast<int>(ToolStatus::kScopeCancelledOrExpired));
            AGV_LOG_WARN("Tool:{} skipped, execution scope cancelled or expired", name_);
            return false;
        }
        status_pin->mutableDataBuffer().setIntValue(static_cast<int>(ToolStatus::kOk));
        if(!checkPinDataCompatible()){
            AGV_LOG_ERROR("CheckPinDataCompatible failed!");
            status_pin->mutableDataBuffer().setIntValue(static_cast<int>(ToolStatus::kPinCheckFailed));
            return false;
        }
        if(!requestOutputData(scope)){
            AGV_LOG_ERROR("RequestOutputData failed!");
            status_pin->mutableDataBuffer().setIntValue(static_cast<int>(ToolStatus::kRequestOutputDataFailed));
            return false;
        }
        return true;
    }

    const SourcePin* Tool::getSourcePin(const PinKey &key) const
    {
        const auto it = source_pins_.find(key);
        if(it == source_pins_.end() || it->second == nullptr){
            return nullptr;
        }
        return it->second.get();
    }

    const SinkPin* Tool::getSinkPin(const PinKey &key) const
    {
        const auto it = sink_pins_.find(key);
        if(it == sink_pins_.end() || it->second == nullptr){
            return nullptr;
        }
        return it->second.get();
    }

    SourcePin* Tool::getSourcePin(const PinKey &key)
    {
        const auto it = source_pins_.find(key);
        if(it == source_pins_.end() || it->second == nullptr){
            return nullptr;
        }
        return it->second.get();
    }

    SinkPin* Tool::getSinkPin(const PinKey &key) 
    {
        const auto it = sink_pins_.find(key);
        if(it == sink_pins_.end() || it->second == nullptr){
            return nullptr;
        }
        return it->second.get();
    }

    bool Tool::checkPinDataCompatible() const
    {
        for(const auto& kv : sink_pins_){
            const auto* sink_pin = kv.second.get();
            if(sink_pin == nullptr || sink_pin->optional()){
                continue;
            }
            const auto* source_pin = sink_pin->source();
            if(source_pin == nullptr){
                AGV_LOG_WARN("No source bound at sink pin:{}", kv.first);
                return false;
            }
            const auto& source_spec = source_pin->desc().spec;
            if(!sink_pin->desc().spec.compatibleWith(source_spec)){
                AGV_LOG_WARN("Source pin's data spec is not compatible with sink pin's:{}", kv.first);
                return false;
            }
        }
        return true;
    }

    void Tool::addSinkPin(const PinKey& key, SinkPinSPtr pin)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot add input pin:{} , tool:{}", key, name_);
            return;
        }
        if(pin != nullptr && sink_pins_.find(key) == sink_pins_.end()){
            pin->mutableDesc().owner = this;
            sink_pins_[key] = std::move(pin);
            if(auto* process = hostProcess(); process != nullptr){
                process->invalidateExecutionPlan();
            }
        }
    }

    void Tool::addSourcePin(const PinKey& key, SourcePinSPtr pin)
    {
        if(layout_sealed_){
            AGV_LOG_ERROR("Pin layout is sealed, cannot add output pin:{} , tool:{}", key, name_);
            return;
        }
        if(pin != nullptr && source_pins_.find(key) == source_pins_.end()){
            pin->mutableDesc().owner = this;
            source_pins_[key] = std::move(pin);
            if(auto* process = hostProcess(); process != nullptr){
                process->invalidateExecutionPlan();
            }
        }
    }

    bool Tool::declareSinkPins(std::span<const PinDecl> pins)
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
            if(!batch.insert(decl.key).second || sink_pins_.find(decl.key) != sink_pins_.end()){
                AGV_LOG_ERROR("Duplicate input pin:{} , tool:{}", decl.key, name_);
                return false;
            }
            if(source_pins_.find(decl.key) != source_pins_.end()){
                AGV_LOG_ERROR("Input pin:{} conflicts with an output pin, tool:{}", decl.key, name_);
                return false;
            }
            if(decl.spec.data_type == DataType::kUnk){
                AGV_LOG_ERROR("Input pin:{} has invalid data type, tool:{}", decl.key, name_);
                return false;
            }
        }
        // 整批校验通过后再写入，避免留下半批布局。
        for(const auto& decl : pins){
            auto pin = std::make_shared<SinkPin>(decl.spec, decl.optional);
            pin->mutableDesc().alias = decl.alias;
            if(!decl.default_value.isNull()){
                pin->setDefaultValue(decl.default_value);
            }
            addSinkPin(decl.key, std::move(pin));
        }
        return true;
    }

    bool Tool::declareSourcePins(std::span<const PinDecl> pins)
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
            if(!batch.insert(decl.key).second || source_pins_.find(decl.key) != source_pins_.end()){
                AGV_LOG_ERROR("Duplicate output pin:{} , tool:{}", decl.key, name_);
                return false;
            }
            if(sink_pins_.find(decl.key) != sink_pins_.end()){
                AGV_LOG_ERROR("Output pin:{} conflicts with an input pin, tool:{}", decl.key, name_);
                return false;
            }
            if(decl.spec.data_type == DataType::kUnk){
                AGV_LOG_ERROR("Output pin:{} has invalid data type, tool:{}", decl.key, name_);
                return false;
            }
        }
        for(const auto& decl : pins){
            auto pin = std::make_shared<SourcePin>(decl.spec);
            pin->mutableDesc().alias = decl.alias;
            addSourcePin(decl.key, std::move(pin));
        }
        return true;
    }

    bool Tool::declareSinkPins(std::initializer_list<PinDecl> pins)
    {
        return declareSinkPins(std::span<const PinDecl>(pins.begin(), pins.size()));
    }

    bool Tool::declareSourcePins(std::initializer_list<PinDecl> pins)
    {
        return declareSourcePins(std::span<const PinDecl>(pins.begin(), pins.size()));
    }

    void Tool::sealPinLayout()
    {
        layout_sealed_ = true;
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, PropertyEditorHint editor_hint)
    {
        return declareProperty(key, spec, alias, PropertyValue(), editor_hint);
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, int default_value,
        PropertyEditorHint editor_hint)
    {
        return declareProperty(key, spec, alias, PropertyValue::Int(default_value), editor_hint);
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, float default_value,
        PropertyEditorHint editor_hint)
    {
        return declareProperty(key, spec, alias, PropertyValue::Float(default_value), editor_hint);
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, const String &default_value,
        PropertyEditorHint editor_hint)
    {
        return declareProperty(key, spec, alias, PropertyValue::Str(default_value), editor_hint);
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, bool default_value,
        PropertyEditorHint editor_hint)
    {
        return declareProperty(key, spec, alias, PropertyValue::Bool(default_value), editor_hint);
    }

    bool Tool::declareProperty(const PinKey &key, const DataSpec &spec, const String &alias, const PropertyValue &default_value,
        PropertyEditorHint editor_hint)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        if(key.empty() || properties_.find(key) != properties_.end()){
            AGV_LOG_WARN("Property:{} is empty or already declared, tool:{}", key, name_);
            return false;
        }
        auto property = std::make_unique<ToolProperty>(spec);
        property->mutableDesc().alias = alias;
        property->mutableDesc().default_value = default_value;
        property->mutableDesc().editor_hint = editor_hint;
        if(!default_value.isNull()){
            // 默认值只支持定长标量：数组的初值长度由使用者自己 resize。
            if(!spec.isStaticArray()){
                AGV_LOG_WARN("Property:{} is an array, default value is ignored, tool:{}", key, name_);
            }else{
                auto& buffer = property->mutableDataBuffer();
                if(default_value.type == DataType::kInt && spec.data_type == DataType::kInt){
                    buffer.setIntValue(default_value.int_value);
                }else if(default_value.type == DataType::kFloat && spec.data_type == DataType::kFloat){
                    buffer.setFloatValue(default_value.float_value);
                }else if(default_value.type == DataType::kString && spec.data_type == DataType::kString){
                    buffer.setStringValue(default_value.string_value.c_str());
                }else if(default_value.type == DataType::kBytes && spec.data_type == DataType::kBytes && !default_value.bytes_value.empty()){
                    buffer.setBytesValue(default_value.bytes_value.data(), default_value.bytes_value.size());
                }else if(default_value.type == DataType::kBool && spec.data_type == DataType::kBool){
                    buffer.setBoolValue(default_value.bool_value);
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
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return;
        }
        property_validator_ = std::move(validator);
    }

    void Tool::setPropertyChangedHandler(PropertyChangedHandler handler)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return;
        }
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

    PinKey Tool::getSourcePinKey(const SourcePin *pin) const
    {
        for(const auto& kv : source_pins_){
            if(kv.second.get() == pin){
                return kv.first;
            }
        }
        return "";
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

    std::optional<bool> Tool::propertyBool(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        return property->dataBuffer().getBoolValue(idx);
    }

    std::optional<String> Tool::propertyString(const PinKey &key, size_t idx) const
    {
        const auto* property = findProperty(key);
        if(property == nullptr){
            return std::nullopt;
        }
        return property->dataBuffer().getStringValueCopy(idx);
    }

    MultiStrings Tool::propertyStrings(const PinKey &key) const
    {
        const auto* property = findProperty(key);
        return property != nullptr ? property->dataBuffer().getAllStringValues() : MultiStrings();
    }

    bool Tool::setPropertyInt(const PinKey &key, int v, size_t idx)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kInt){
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

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyFloat(const PinKey &key, float v, size_t idx)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kFloat){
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

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyBool(const PinKey &key, bool v, size_t idx)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kBool){
            AGV_LOG_WARN("Property:{} is not declared as bool, tool:{}", key, name_);
            return false;
        }
        if(idx >= property->dataBuffer().valueSize()){
            AGV_LOG_ERROR("Property:{} index:{} out of range, size:{}, tool:{}", key, idx, property->dataBuffer().valueSize(), name_);
            return false;
        }
        if(!validatePropertyValue(key, PropertyValue::Bool(v))){
            AGV_LOG_WARN("Property:{} rejected value:{}, tool:{}", key, v, name_);
            return false;
        }
        property->mutableDataBuffer().setBoolValue(v, idx);

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyString(const PinKey &key, const String &v, size_t idx)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kString){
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

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::setPropertyStrings(const PinKey &key, const MultiStrings &values)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kString){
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

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::resizeProperty(const PinKey &key, size_t size)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr){
            AGV_LOG_WARN("Property:{} is not declared, tool:{}", key, name_);
            return false;
        }
        if(!property->mutableDataBuffer().resize(size)){
            return false;
        }

        if(config_lock.owns_lock()){
            config_lock.unlock();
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
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
        auto* property = findProperty(key);
        if(property == nullptr || property->desc().spec.data_type != DataType::kBytes){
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

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    bool Tool::resetProperty(const PinKey &key)
    {
        std::unique_lock<std::recursive_mutex> config_lock;
        if(!acquireConfigurationLock(config_lock)){
            return false;
        }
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

            if(config_lock.owns_lock()){
                config_lock.unlock();
            }
            notifyPropertyChanged(key);
            return true;
        }
        const auto& default_value = property->desc().default_value;
        if(default_value.isNull()){
            return false;
        }
        if(default_value.type == DataType::kInt && property->desc().spec.data_type == DataType::kInt){
            buffer.setIntValue(default_value.int_value);
        }else if(default_value.type == DataType::kFloat && property->desc().spec.data_type == DataType::kFloat){
            buffer.setFloatValue(default_value.float_value);
        }else if(default_value.type == DataType::kString && property->desc().spec.data_type == DataType::kString){
            buffer.setStringValue(default_value.string_value.c_str());
        }else if(default_value.type == DataType::kBytes && property->desc().spec.data_type == DataType::kBytes){
            buffer.setBytesValue(default_value.bytes_value.data(), default_value.bytes_value.size());
        }else if(default_value.type == DataType::kBool && property->desc().spec.data_type == DataType::kBool){
            buffer.setBoolValue(default_value.bool_value);
        }else{
            AGV_LOG_WARN("Property:{} default value mismatches declared type, tool:{}", key, name_);
            return false;
        }

        if(config_lock.owns_lock()){
            config_lock.unlock();
        }
        notifyPropertyChanged(key);
        return true;
    }

    void ToolDeleter::operator()(Tool* tool) const
    {
        if(tool == nullptr){
            return;
        }
        if(destroy != nullptr){
            // 删除函数由插件提供：不能允许异常越过 unique_ptr 析构与 DLL 边界。
            try{
                destroy(tool);
            }catch(const std::exception& e){
                AGV_LOG_ERROR("Tool destroy callback failed: {}", e.what());
            }catch(...){
                AGV_LOG_ERROR("Tool destroy callback failed with unknown exception");
            }
            return;
        }
        delete tool;
    }

}
