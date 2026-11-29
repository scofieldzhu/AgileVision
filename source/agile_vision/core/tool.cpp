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
#include "process.h"
#include "procedure.h"
#include "relationship_network.h"
#include "serialize_policy.h"
#include "serialization_frame.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/basic/log_service.h"
using namespace agv;

namespace agv::core {

    namespace
    {
        /// @brief 写入一条引脚记录：key、方向、规格、别名、弃用/可选标记。
        /// v3 起引脚记录不再有载荷槽：引脚数据是瞬时值，不参与持久化。
        void WritePinRecord(
            ByteBuffer& payload,
            const PinKey& key,
            PinDirection direction,
            const PinDesc& desc,
            bool optional)
        {
            detail::WriteString(payload, String(key));
            detail::WriteU8(payload, static_cast<uint8_t>(direction));
            const auto spec_bytes = desc.spec.serializeToBytes();
            detail::WriteBytes(payload, spec_bytes.data(), spec_bytes.size());
            detail::WriteString(payload, desc.alias);
            detail::WriteU8(payload, desc.deprecated ? 1 : 0);
            detail::WriteU8(payload, optional ? 1 : 0);
        }

        /// @brief 写入一条属性记录：key、规格、别名与值载荷。属性不属于引脚表。
        void WritePropertyRecord(ByteBuffer& payload, const PinKey& key, const PropertyDesc& desc, const ByteBuffer& value_bytes)
        {
            detail::WriteString(payload, String(key));
            const auto spec_bytes = desc.spec.serializeToBytes();
            detail::WriteBytes(payload, spec_bytes.data(), spec_bytes.size());
            detail::WriteString(payload, desc.alias);
            detail::WriteBytes(payload, value_bytes.data(), value_bytes.size());
        }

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

        /// @brief 按 key 取引脚且不看弃用标记：反序列化回填帧内容时需要看到全部记录。
        template <typename PinDict>
        typename PinDict::mapped_type::element_type* FindRawPin(PinDict& dict, const PinKey& key)
        {
            const auto it = dict.find(key);
            return it != dict.end() ? it->second.get() : nullptr;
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

    bool Tool::requestOutputData()
    {
        return false;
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
        detail::TopologyContext ctx;
        return serializeTree(ctx);
    }

    ByteBuffer Tool::serializeTree(detail::TopologyContext& ctx) const
    {
        if(ctx.depth >= detail::kMaxTreeDepth || ctx.node_count >= detail::kMaxTreeNodes){
            AGV_LOG_ERROR("Tool tree depth/node limit exceeded at iid:{}", iid_);
            return ByteBuffer();
        }
        ++ctx.node_count;
        ByteBuffer payload;
        detail::WriteString(payload, getClsGuid());
        detail::WriteString(payload, iid_);
        detail::WriteString(payload, name_);
        const size_t pin_count = input_pins_.size() + output_pins_.size();
        detail::WriteU32(payload, static_cast<uint32_t>(pin_count));
        for(const auto& kv : input_pins_){
            if(kv.second != nullptr){
                WritePinRecord(payload, kv.first, PinDirection::kIn, kv.second->desc(), kv.second->optional());
            }
        }
        for(const auto& kv : output_pins_){
            if(kv.second != nullptr){
                WritePinRecord(payload, kv.first, PinDirection::kOut, kv.second->desc(), false);
            }
        }
        const auto linkages = collectPinLinkages();
        detail::WriteU32(payload, static_cast<uint32_t>(linkages.size()));
        for(const auto& linkage : linkages){
            detail::WriteString(payload, std::string(linkage.consume_pin_key));
            detail::WriteString(payload, linkage.producer != nullptr ? linkage.producer->iid() : std::string());
            detail::WriteString(payload, std::string(linkage.produce_pin_key));
            detail::WriteU32(payload, linkage.data_location);
        }
        // 属性段：v2 起属性与引脚分表；v1 旧帧没有该段，属性写在旧的属性引脚记录里。
        detail::WriteU32(payload, detail::kPropertySegmentMagic);
        detail::WriteU32(payload, static_cast<uint32_t>(properties_.size()));
        for(const auto& kv : properties_){
            if(kv.second != nullptr){
                WritePropertyRecord(payload, kv.first, kv.second->desc(), kv.second->serializeToBytes());
            }
        }
        // 可选子过程段：带独立 magic，旧帧无此段也能按原有字段解析。
        const auto* manager = getProcessManager();
        const bool has_children = manager != nullptr && manager->size() > 0;
        detail::WriteU32(payload, detail::kChildProcessSegmentMagic);
        detail::WriteU8(payload, has_children ? 1 : 0);
        if(has_children){
            detail::WriteString(payload, manager->activeProcessIid());
            detail::WriteU32(payload, static_cast<uint32_t>(manager->size()));
            ++ctx.depth;
            for(const auto& child : *manager){
                const auto child_bytes = child == nullptr ? ByteBuffer() : child->serializeToBytes(ctx);
                if(child_bytes.empty()){
                    return ByteBuffer();
                }
                detail::WriteBytes(payload, child_bytes.data(), child_bytes.size());
            }
            --ctx.depth;
        }
        ByteBuffer out;
        detail::WriteFrameHeader(out, detail::kToolFrameMagic, static_cast<uint32_t>(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    size_t Tool::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return loadTopologyBytes(buffer, size, nullptr);
    }

    size_t Tool::loadTopologyBytes(ConsBytePtr buffer, size_t size, std::vector<PinBinding>* bindings)
    {
        detail::TopologyContext ctx;
        return loadTopologyBytes(buffer, size, bindings, nullptr, ctx);
    }

    bool Tool::restorePin(const PinKey& key, PinDirection direction, const DataSpec& spec)
    {
        // 这里不能走 getXxxPin：弃用引脚会被过滤掉，反序列化需要看到全部记录。
        if(input_pins_.find(key) != input_pins_.end() || output_pins_.find(key) != output_pins_.end()){
            return true;
        }
        switch(direction){
            case PinDirection::kIn:
                addInputPin(key, std::make_shared<InputPin>(spec));
                return true;
            case PinDirection::kOut:
                addOutputPin(key, std::make_shared<OutputPin>(spec));
                return true;
            default:
                return false;
        }
    }

    size_t Tool::loadTopologyBytes(ConsBytePtr buffer, size_t size, std::vector<PinBinding>* bindings,
                                   ToolFactory* factory, detail::TopologyContext& ctx)
    {
        if(buffer == nullptr || size < 12){
            return 0;
        }
        auto cur = buffer;
        size_t left = size;
        uint32_t payload_size = 0;
        uint32_t frame_version = 0;
        if(!detail::ReadFrameHeader(cur, left, detail::kToolFrameMagic, payload_size, &frame_version)){
            return 0;
        }
        // v1/v2 的引脚记录带一个载荷槽（v2 恒空，v1 用于属性），v3 起彻底移除。
        const bool has_pin_payload = frame_version <= 2;
        std::string clsid;
        std::string loaded_iid;
        std::string loaded_name;
        if(!detail::ReadString(cur, left, clsid)){
            return 0;
        }
        if(!detail::ReadString(cur, left, loaded_iid)){
            return 0;
        }
        if(!detail::ReadString(cur, left, loaded_name)){
            return 0;
        }
        if(clsid != getClsGuid()){
            AGV_LOG_ERROR("Tool clsid mismatch, expected:{} got:{}", getClsGuid(), clsid);
            return 0;
        }
        iid_ = loaded_iid;
        name_ = loaded_name;
        uint32_t pin_count = 0;
        if(!detail::ReadU32(cur, left, pin_count)){
            return 0;
        }
        for(uint32_t i = 0; i < pin_count; ++i){
            std::string key;
            std::string alias;
            uint8_t type = 0;
            uint8_t deprecated = 0;
            uint8_t optional = 0;
            ConsBytePtr spec_data = nullptr;
            ConsBytePtr prop_data = nullptr;
            size_t spec_size = 0;
            size_t prop_size = 0;
            if(!detail::ReadString(cur, left, key)){
                return 0;
            }
            if(!detail::ReadU8(cur, left, type)){
                return 0;
            }
            if(!detail::ReadBytes(cur, left, spec_data, spec_size)){
                return 0;
            }
            if(!detail::ReadString(cur, left, alias)){
                return 0;
            }
            if(!detail::ReadU8(cur, left, deprecated)){
                return 0;
            }
            if(!detail::ReadU8(cur, left, optional)){
                return 0;
            }
            if(has_pin_payload && !detail::ReadBytes(cur, left, prop_data, prop_size)){
                return 0;
            }
            DataSpec spec;
            if(spec_size == 0 || spec.loadBytes(spec_data, spec_size) == 0){
                return 0;
            }
            const auto record_kind = static_cast<uint8_t>(type);
            switch(record_kind){
                case detail::kPinRecordInput:
                {
                    if(!restorePin(key, PinDirection::kIn, spec)){
                        return 0;
                    }
                    auto* input = FindRawPin(input_pins_, key);
                    if(input == nullptr){
                        return 0;
                    }
                    input->mutableDesc().alias = alias;
                    input->mutableDesc().deprecated = deprecated != 0;
                    input->setOptional(optional != 0);
                    break;
                }
                case detail::kPinRecordOutput:
                {
                    if(!restorePin(key, PinDirection::kOut, spec)){
                        return 0;
                    }
                    auto* output = FindRawPin(output_pins_, key);
                    if(output == nullptr){
                        return 0;
                    }
                    output->mutableDesc().alias = alias;
                    output->mutableDesc().deprecated = deprecated != 0;
                    break;
                }
                case detail::kPinRecordLegacyProperty:
                {
                    // v1 帧把属性塞在引脚记录里：迁入属性表。v3 没有载荷槽，出现该类型即判畸形。
                    if(!has_pin_payload || !restoreProperty(key, spec, alias, prop_data, prop_size)){
                        return 0;
                    }
                    break;
                }
                default:
                    return 0;
            }
        }
        uint32_t link_count = 0;
        if(!detail::ReadU32(cur, left, link_count)){
            return 0;
        }
        if(bindings != nullptr){
            bindings->clear();
            bindings->reserve(link_count);
        }
        for(uint32_t i = 0; i < link_count; ++i){
            PinBinding binding;
            if(!detail::ReadString(cur, left, binding.consume_pin_key)){
                return 0;
            }
            if(!detail::ReadString(cur, left, binding.producer_iid)){
                return 0;
            }
            if(!detail::ReadString(cur, left, binding.produce_pin_key)){
                return 0;
            }
            if(!detail::ReadU32(cur, left, binding.data_location)){
                return 0;
            }
            if(bindings != nullptr){
                bindings->push_back(std::move(binding));
            }
        }
        // 尾部可选段：v1 只有 PCGM；v2 起先有 PRPS 再有 PCGM。按 magic 逐个解析，与先后顺序无关。
        while(left > 0){
            uint32_t magic = 0;
            if(!detail::ReadU32(cur, left, magic)){
                return 0;
            }
            if(magic == detail::kPropertySegmentMagic){
                uint32_t property_count = 0;
                if(!detail::ReadU32(cur, left, property_count) || property_count > kToolMetaMaxProperties){
                    return 0;
                }
                for(uint32_t i = 0; i < property_count; ++i){
                    std::string prop_key;
                    std::string prop_alias;
                    ConsBytePtr spec_data = nullptr;
                    ConsBytePtr value_data = nullptr;
                    size_t spec_size = 0;
                    size_t value_size = 0;
                    if(!detail::ReadString(cur, left, prop_key)){
                        return 0;
                    }
                    if(!detail::ReadBytes(cur, left, spec_data, spec_size)){
                        return 0;
                    }
                    if(!detail::ReadString(cur, left, prop_alias)){
                        return 0;
                    }
                    if(!detail::ReadBytes(cur, left, value_data, value_size)){
                        return 0;
                    }
                    DataSpec prop_spec;
                    if(spec_size == 0 || prop_spec.loadBytes(spec_data, spec_size) == 0){
                        return 0;
                    }
                    if(!restoreProperty(prop_key, prop_spec, prop_alias, value_data, value_size)){
                        return 0;
                    }
                }
                continue;
            }
            if(magic == detail::kChildProcessSegmentMagic){
                uint8_t has_children = 0;
                if(!detail::ReadU8(cur, left, has_children)){
                    return 0;
                }
                if(has_children != 0){
                    if(ctx.depth >= detail::kMaxTreeDepth){
                        AGV_LOG_ERROR("Child process tree depth limit exceeded at tool:{}", iid_);
                        return 0;
                    }
                    std::string active_iid;
                    uint32_t child_count = 0;
                    if(!detail::ReadString(cur, left, active_iid) || !detail::ReadU32(cur, left, child_count)){
                        return 0;
                    }
                    if(child_count > detail::kMaxTreeNodes){
                        return 0;
                    }
                    std::vector<ByteBuffer> child_frames;
                    child_frames.reserve(child_count);
                    for(uint32_t i = 0; i < child_count; ++i){
                        ConsBytePtr data = nullptr;
                        size_t data_size = 0;
                        if(!detail::ReadBytes(cur, left, data, data_size)){
                            return 0;
                        }
                        child_frames.emplace_back(data, data + data_size);
                    }
                    auto* manager = getMutableProcessManager();
                    if(manager == nullptr){
                        autoCreateProcesManager();
                        manager = getMutableProcessManager();
                    }
                    if(manager == nullptr){
                        return 0;
                    }
                    manager->clear();
                    ctx.depth = ctx.depth + 1;
                    for(const auto& frame : child_frames){
                        auto child = std::make_shared<Process>("");
                        if(child->loadBytes(frame.data(), frame.size(), factory, ctx) == 0){
                            return 0;
                        }
                        manager->appendProcess(std::move(child));
                    }
                    manager->setActiveProcessIid(active_iid);
                }
                continue;
            }
            AGV_LOG_ERROR("Unknown tool frame segment magic:{:#x}, tool:{}", magic, iid_);
            return 0;
        }
        return size - left;
    }

    bool Tool::setPinConnection(const PinKey &consume_key, const ProduceInfo &pi)
    {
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
            return true;
        }
        consume_pin->bind(pi);
        // 在生产者的输出引脚上登记消费者引脚，而非生产者自身
        pi.pin->attach(consume_pin);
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
        auto* status_pin = getOutputPin(kStatusPinKey);
        if(status_pin == nullptr){
            // 帧里的弃用标记可以让 Status 引脚不可见，这里必须防御，否则解引用空指针。
            AGV_LOG_ERROR("Status pin is missing or deprecated, tool:{}", name_);
            return false;
        }
        status_pin->mutableDataBuffer().setIntValue(0);
        if(!checkPinDataCompatible()){
            AGV_LOG_ERROR("CheckPinDataCompatible failed!");
            status_pin->mutableDataBuffer().setIntValue(1);
            return false;
        }
        if(!requestOutputData()){
            AGV_LOG_ERROR("RequestOutputData failed!");
            status_pin->mutableDataBuffer().setIntValue(2);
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
        if(pin != nullptr && input_pins_.find(key) == input_pins_.end()){
            pin->mutableDesc().owner = this;
            input_pins_[key] = std::move(pin);
        }
    }

    void Tool::addOutputPin(const PinKey& key, OutputPinSPtr pin)
    {
        if(pin != nullptr && output_pins_.find(key) == output_pins_.end()){
            pin->mutableDesc().owner = this;
            output_pins_[key] = std::move(pin);
        }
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

    bool Tool::restoreProperty(const PinKey &key, const DataSpec &spec, const String &alias, const ConsBytePtr payload, size_t payload_size)
    {
        auto it = properties_.find(key);
        if(it == properties_.end()){
            it = properties_.emplace(key, std::make_unique<ToolProperty>(spec)).first;
        }else if(!it->second->desc().spec.compatibleWith(spec)){
            AGV_LOG_ERROR("Property:{} spec mismatches declared spec, tool:{}", key, name_);
            return false;
        }
        it->second->mutableDesc().alias = alias;
        if(payload_size > 0 && it->second->loadBytes(payload, payload_size) == 0){
            return false;
        }
        return true;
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
