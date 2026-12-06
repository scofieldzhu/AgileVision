/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool.h  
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

#include "topology_codec.h"
#include <memory>
#include <string>
#include "sink_pin.h"
#include "source_pin.h"
#include "procedure.h"
#include "process.h"
#include "property.h"
#include "solution.h"
#include "tool.h"
#include "tool_factory.h"
#include "agile_vision/basic/log_service.h"

namespace agv::core {

    namespace
    {
        /// @brief 写入一条引脚记录：key、方向、规格、别名、弃用/可选标记。
        /// v3 起引脚记录不再有载荷槽：引脚数据是瞬时值，不参与持久化。
        void WritePinRecord(ByteBuffer& payload, const PinKey& key, PinDirection direction, const PinDesc& desc, bool optional)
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

    }

    bool TopologyCodec::EnsurePin(
        Tool &tool,
        const PinKey &key,
        PinDirection direction,
        const DataSpec &spec,
        SinkPin **out_input,
        SourcePin **out_output)
    {
        *out_input = nullptr;
        *out_output = nullptr;
        const auto input_it = tool.sink_pins_.find(key);
        const auto output_it = tool.source_pins_.find(key);
        // Pin 布局由工具类型在构造期声明并封闭：帧只能校验/更新元数据，不能新增端口。
        if(direction == PinDirection::kIn){
            if(output_it != tool.source_pins_.end()){
                AGV_LOG_ERROR("Pin:{} is declared as output but frame says input, tool:{}", key, tool.name_);
                return false;
            }
            if(input_it == tool.sink_pins_.end()){
                AGV_LOG_ERROR("Input pin:{} is not declared by tool:{}", key, tool.name_);
                return false;
            }
            if(!input_it->second->desc().spec.compatibleWith(spec)){
                AGV_LOG_ERROR("Input pin:{} spec mismatches frame, tool:{}", key, tool.name_);
                return false;
            }
            *out_input = input_it->second.get();
            return true;
        }
        if(input_it != tool.sink_pins_.end()){
            AGV_LOG_ERROR("Pin:{} is declared as input but frame says output, tool:{}", key, tool.name_);
            return false;
        }
        if(output_it == tool.source_pins_.end()){
            AGV_LOG_ERROR("Output pin:{} is not declared by tool:{}", key, tool.name_);
            return false;
        }
        if(!output_it->second->desc().spec.compatibleWith(spec)){
            AGV_LOG_ERROR("Output pin:{} spec mismatches frame, tool:{}", key, tool.name_);
            return false;
        }
        *out_output = output_it->second.get();
        return true;
    }

    ToolProperty* TopologyCodec::EnsureProperty(Tool &tool, const PinKey &key, const DataSpec &spec, const String &alias)
    {
        auto it = tool.properties_.find(key);
        if(it == tool.properties_.end()){
            auto property = std::make_unique<ToolProperty>(spec);
            property->mutableDesc().alias = alias;
            it = tool.properties_.emplace(key, std::move(property)).first;
        }else if(!it->second->desc().spec.compatibleWith(spec)){
            AGV_LOG_ERROR("Property:{} spec mismatches declared spec, tool:{}", key, tool.name_);
            return nullptr;
        }
        it->second->mutableDesc().alias = alias;
        return it->second.get();
    }

    ByteBuffer TopologyCodec::Write(const Solution &solution)
    {
        return WriteSolution(solution);
    }

    ByteBuffer TopologyCodec::Write(const Procedure &procedure)
    {
        detail::TopologyContext ctx;
        return WriteProcedure(procedure, ctx);
    }

    ByteBuffer TopologyCodec::Write(const Process &process)
    {
        detail::TopologyContext ctx;
        return WriteProcess(process, ctx);
    }

    ByteBuffer TopologyCodec::Write(const Tool &tool)
    {
        detail::TopologyContext ctx;
        return WriteTool(tool, ctx);
    }

    ByteBuffer TopologyCodec::WriteSolution(const Solution &solution)
    {
        ByteBuffer payload;
        detail::WriteU32(payload, static_cast<uint32_t>(solution.procedure_list_.size()));
        for(const auto& procedure : solution.procedure_list_){
            // 每个流程独立计数，与旧实现（Procedure::serializeToBytes 内新建 ctx）保持一致。
            detail::TopologyContext procedure_ctx;
            const auto bytes = WriteProcedure(*procedure, procedure_ctx);
            detail::WriteBytes(payload, bytes.data(), bytes.size());
        }
        ByteBuffer out;
        detail::WriteFrameHeader(out, detail::kSolutionFrameMagic, static_cast<uint32_t>(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    ByteBuffer TopologyCodec::WriteProcedure(const Procedure &procedure, detail::TopologyContext &ctx)
    {
        ByteBuffer payload;
        detail::WriteString(payload, procedure.iid_);
        detail::WriteString(payload, procedure.alias_);
        detail::WriteU8(payload, procedure.active_run_ ? 1 : 0);
        const auto process_bytes = WriteProcess(*procedure.root_, ctx);
        if(process_bytes.empty()){
            return ByteBuffer();
        }
        detail::WriteBytes(payload, process_bytes.data(), process_bytes.size());
        ByteBuffer out;
        detail::WriteFrameHeader(out, detail::kProcedureFrameMagic, static_cast<uint32_t>(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    ByteBuffer TopologyCodec::WriteProcess(const Process &process, detail::TopologyContext &ctx)
    {
        if(ctx.depth >= detail::kMaxTreeDepth || ctx.node_count >= detail::kMaxTreeNodes){
            AGV_LOG_ERROR("Process tree depth/node limit exceeded at iid:{}", process.iid_);
            return ByteBuffer();
        }
        ++ctx.node_count;
        ByteBuffer payload;
        detail::WriteString(payload, process.iid_);
        detail::WriteString(payload, process.alias_);
        std::vector<ConstToolPtr> valid_tools;
        valid_tools.reserve(process.tools_.size());
        for(const auto& tool : process.tools_){
            if(tool != nullptr){
                valid_tools.push_back(tool.get());
            }
        }
        detail::WriteU32(payload, static_cast<uint32_t>(valid_tools.size()));
        for(const auto* tool : valid_tools){
            const auto bytes = WriteTool(*tool, ctx);
            if(bytes.empty()){
                return ByteBuffer();
            }
            detail::WriteBytes(payload, bytes.data(), bytes.size());
        }
        // 子过程段：子图由 Process 聚合引用（方案 B，v5；v6 去掉 active_iid）。
        detail::WriteU32(payload, detail::kChildProcessSegmentMagic);
        const bool has_children = !process.child_processes_.empty();
        detail::WriteU8(payload, has_children ? 1 : 0);
        if(has_children){
            detail::WriteU32(payload, static_cast<uint32_t>(process.child_processes_.size()));
            ++ctx.depth;
            for(const auto& child : process.child_processes_){
                const auto child_bytes = child == nullptr ? ByteBuffer() : WriteProcess(*child, ctx);
                if(child_bytes.empty()){
                    return ByteBuffer();
                }
                detail::WriteBytes(payload, child_bytes.data(), child_bytes.size());
            }
            --ctx.depth;
        }
        ByteBuffer out;
        detail::WriteFrameHeader(out, detail::kProcessFrameMagic, static_cast<uint32_t>(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    ByteBuffer TopologyCodec::WriteTool(const Tool &tool, detail::TopologyContext &ctx)
    {
        if(ctx.depth >= detail::kMaxTreeDepth || ctx.node_count >= detail::kMaxTreeNodes){
            AGV_LOG_ERROR("Tool tree depth/node limit exceeded at iid:{}", tool.iid_);
            return ByteBuffer();
        }
        ++ctx.node_count;
        ByteBuffer payload;
        detail::WriteString(payload, tool.getClsGuid());
        detail::WriteString(payload, tool.iid_);
        detail::WriteString(payload, tool.name_);
        const size_t pin_count = tool.sink_pins_.size() + tool.source_pins_.size();
        detail::WriteU32(payload, static_cast<uint32_t>(pin_count));
        for(const auto& kv : tool.sink_pins_){
            if(kv.second != nullptr){
                WritePinRecord(payload, kv.first, PinDirection::kIn, kv.second->desc(), kv.second->optional());
            }
        }
        for(const auto& kv : tool.source_pins_){
            if(kv.second != nullptr){
                WritePinRecord(payload, kv.first, PinDirection::kOut, kv.second->desc(), false);
            }
        }
        const auto linkages = tool.collectSinkLinkages();
        detail::WriteU32(payload, static_cast<uint32_t>(linkages.size()));
        for(const auto& linkage : linkages){
            detail::WriteString(payload, linkage.sink_key);
            detail::WriteString(payload, linkage.source != nullptr ? linkage.source->iid() : std::string());
            detail::WriteString(payload, linkage.source_key);
        }
        // 属性段：v2 起属性与引脚分表；v1 旧帧没有该段，属性写在旧的属性引脚记录里。
        detail::WriteU32(payload, detail::kPropertySegmentMagic);
        detail::WriteU32(payload, static_cast<uint32_t>(tool.properties_.size()));
        for(const auto& kv : tool.properties_){
            if(kv.second != nullptr){
                WritePropertyRecord(payload, kv.first, kv.second->desc(), kv.second->serializeToBytes());
            }
        }
        // 可选子过程段：带独立 magic，旧帧无此段也能按原有字段解析。
        ByteBuffer out;
        detail::WriteFrameHeader(out, detail::kToolFrameMagic, static_cast<uint32_t>(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }

    size_t TopologyCodec::Read(ConsBytePtr buffer, size_t size, Solution &out, ToolFactory *factory)
    {
        return ReadSolution(buffer, size, out, factory);
    }

    size_t TopologyCodec::Read(ConsBytePtr buffer, size_t size, Procedure &out, ToolFactory *factory)
    {
        return ReadProcedure(buffer, size, out, factory);
    }

    size_t TopologyCodec::Read(ConsBytePtr buffer, size_t size, Process &out, ToolFactory *factory)
    {
        detail::TopologyContext ctx;
        return ReadProcess(buffer, size, out, factory, ctx);
    }

    size_t TopologyCodec::Read(ConsBytePtr buffer, size_t size, Tool &out, ToolFactory *factory)
    {
        detail::TopologyContext ctx;
        return ReadTool(buffer, size, out, factory, ctx, nullptr);
    }

    size_t TopologyCodec::ReadSolution(ConsBytePtr buffer, size_t size, Solution &out, ToolFactory *factory)
    {
        if(buffer == nullptr || size < 12){
            return 0;
        }
        auto cur = buffer;
        size_t left = size;
        uint32_t payload_size = 0;
        if(!detail::ReadFrameHeader(cur, left, detail::kSolutionFrameMagic, payload_size)){
            return 0;
        }
        uint32_t procedure_count = 0;
        if(!detail::ReadU32(cur, left, procedure_count)){
            return 0;
        }
        std::vector<Solution::ProcedureUPtr> restored;
        restored.reserve(procedure_count);
        for(uint32_t i = 0; i < procedure_count; ++i){
            ConsBytePtr data = nullptr;
            size_t data_size = 0;
            if(!detail::ReadBytes(cur, left, data, data_size)){
                return 0;
            }
            auto procedure = std::make_unique<Procedure>("");
            if(ReadProcedure(data, data_size, *procedure, factory) == 0){
                return 0;
            }
            restored.push_back(std::move(procedure));
        }
        out.removeAll();
        out.procedure_list_ = std::move(restored);
        return size - left;
    }

    size_t TopologyCodec::ReadProcedure(ConsBytePtr buffer, size_t size, Procedure &out, ToolFactory *factory)
    {
        if(buffer == nullptr || size < 12){
            return 0;
        }
        auto cur = buffer;
        size_t left = size;
        uint32_t payload_size = 0;
        if(!detail::ReadFrameHeader(cur, left, detail::kProcedureFrameMagic, payload_size)){
            return 0;
        }
        std::string loaded_iid;
        std::string loaded_alias;
        uint8_t active = 0;
        ConsBytePtr process_data = nullptr;
        size_t process_size = 0;
        if(!detail::ReadString(cur, left, loaded_iid)){
            return 0;
        }
        if(!detail::ReadString(cur, left, loaded_alias)){
            return 0;
        }
        if(!detail::ReadU8(cur, left, active)){
            return 0;
        }
        if(!detail::ReadBytes(cur, left, process_data, process_size)){
            return 0;
        }
        detail::TopologyContext ctx;
        if(ReadProcess(process_data, process_size, *out.root_, factory, ctx) == 0){
            return 0;
        }
        out.iid_ = loaded_iid;
        out.alias_ = loaded_alias;
        out.active_run_ = active != 0;
        return size - left;
    }

    size_t TopologyCodec::ReadProcess(ConsBytePtr buffer, size_t size, Process &out, ToolFactory *factory, detail::TopologyContext &ctx)
    {
        if(buffer == nullptr || size < 12){
            return 0;
        }
        if(ctx.depth >= detail::kMaxTreeDepth || ctx.node_count >= detail::kMaxTreeNodes){
            return 0;
        }
        ++ctx.node_count;
        auto cur = buffer;
        size_t left = size;
        uint32_t payload_size = 0;
        uint32_t frame_version = 0;
        if(!detail::ReadFrameHeader(cur, left, detail::kProcessFrameMagic, payload_size, &frame_version)){
            return 0;
        }
        std::string loaded_iid;
        std::string loaded_alias;
        if(!detail::ReadString(cur, left, loaded_iid) || !detail::ReadString(cur, left, loaded_alias)){
            return 0;
        }
        uint32_t tool_count = 0;
        if(!detail::ReadU32(cur, left, tool_count)){
            return 0;
        }
        std::vector<ByteBuffer> tool_frames;
        tool_frames.reserve(tool_count);
        for(uint32_t i = 0; i < tool_count; ++i){
            ConsBytePtr data = nullptr;
            size_t data_size = 0;
            if(!detail::ReadBytes(cur, left, data, data_size)){
                return 0;
            }
            tool_frames.emplace_back(data, data + data_size);
        }
        // 子过程段（v5 起）：本过程共享持有的子图；旧帧此处 left == 0。
        std::vector<Process::ProcessSPtr> restored_children;
        if(left > 0){
            uint32_t child_magic = 0;
            if(!detail::ReadU32(cur, left, child_magic) || child_magic != detail::kChildProcessSegmentMagic){
                AGV_LOG_ERROR("Unexpected process frame segment magic:{:#x}", child_magic);
                return 0;
            }
            uint8_t has_children = 0;
            if(!detail::ReadU8(cur, left, has_children)){
                return 0;
            }
            if(has_children != 0){
                // v5 及更早帧在此处还有一个从未被消费的 active_iid；v6 起删除。
                if(frame_version < 6){
                    std::string legacy_active_iid;
                    if(!detail::ReadString(cur, left, legacy_active_iid)){
                        return 0;
                    }
                }
                uint32_t child_count = 0;
                if(!detail::ReadU32(cur, left, child_count)){
                    return 0;
                }
                if(child_count > detail::kMaxTreeNodes){
                    return 0;
                }
                restored_children.reserve(child_count);
                ctx.depth = ctx.depth + 1;
                for(uint32_t i = 0; i < child_count; ++i){
                    ConsBytePtr data = nullptr;
                    size_t data_size = 0;
                    if(!detail::ReadBytes(cur, left, data, data_size)){
                        return 0;
                    }
                    auto child = std::make_shared<Process>("");
                    if(ReadProcess(data, data_size, *child, factory, ctx) == 0){
                        return 0;
                    }
                    restored_children.push_back(std::move(child));
                }
                ctx.depth = ctx.depth - 1;
            }
        }
        std::vector<ToolUPtr> new_tools;
        std::vector<std::vector<PinBinding>> all_bindings;
        new_tools.reserve(tool_frames.size());
        all_bindings.reserve(tool_frames.size());
        for(const auto& frame : tool_frames){
            if(frame.size() < 12 + 4){
                return 0;
            }
            // 工具帧的 payload 前两个字段是 clsid 与 iid，先解析出来用于工厂重建。
            auto meta_cur = frame.data() + 12;
            size_t meta_left = frame.size() - 12;
            std::string clsid;
            std::string tool_iid;
            if(!detail::ReadString(meta_cur, meta_left, clsid) || !detail::ReadString(meta_cur, meta_left, tool_iid)){
                return 0;
            }
            ToolUPtr tool = nullptr;
            if(factory != nullptr){
                tool = factory->createTool(clsid, tool_iid);
            }
            if(tool == nullptr){
                for(auto& existing : out.tools_){
                    if(existing != nullptr && existing->iid() == tool_iid){
                        tool = std::move(existing);
                        break;
                    }
                }
            }
            if(tool == nullptr){
                AGV_LOG_ERROR("Rebuild tool:{} of clsid:{} failed!", tool_iid, clsid);
                return 0;
            }
            std::vector<PinBinding> bindings;
            if(ReadTool(frame.data(), frame.size(), *tool, factory, ctx, &bindings) == 0){
                return 0;
            }
            new_tools.push_back(std::move(tool));
            all_bindings.push_back(std::move(bindings));
        }
        const auto find_tool = [&new_tools](const std::string& tool_iid) -> ToolPtr{
            for(const auto& tool : new_tools){
                if(tool->iid() == tool_iid){
                    return tool.get();
                }
            }
            return nullptr;
        };
        for(size_t i = 0; i < new_tools.size(); ++i){
            for(const auto& binding : all_bindings[i]){
                auto* source = find_tool(binding.source_iid);
                if(source == nullptr){
                    AGV_LOG_ERROR("Producer:{} of pin:{} not found!", binding.source_iid, binding.sink_key);
                    return 0;
                }
                const auto* output = source->getSourcePin(binding.source_key);
                if(output == nullptr){
                    AGV_LOG_ERROR("Produce pin:{} of tool:{} not found!", binding.source_key, binding.source_iid);
                    return 0;
                }
                if(!new_tools[i]->connect(binding.sink_key, const_cast<SourcePin*>(output))){
                    return 0;
                }
            }
        }
        out.iid_ = loaded_iid;
        out.alias_ = loaded_alias;
        out.tools_ = std::move(new_tools);
        out.child_processes_ = std::move(restored_children);
        for(const auto& child : out.child_processes_){
            if(child != nullptr){
                child->setParentProcess(&out);
            }
        }
        out.invalidateExecutionPlan();
        for(auto& tool : out.tools_){
            tool->setHostProcess(&out);
        }
        return size - left;
    }

    size_t TopologyCodec::ReadTool(
        ConsBytePtr buffer,
        size_t size,
        Tool &out,
        ToolFactory *factory,
        detail::TopologyContext &ctx,
        std::vector<PinBinding> *bindings)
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
        if(clsid != out.getClsGuid()){
            AGV_LOG_ERROR("Tool clsid mismatch, expected:{} got:{}", out.getClsGuid(), clsid);
            return 0;
        }
        out.iid_ = loaded_iid;
        out.name_ = loaded_name;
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
                    SinkPin* input = nullptr;
                    SourcePin* output = nullptr;
                    if(!EnsurePin(out, key, PinDirection::kIn, spec, &input, &output) || input == nullptr){
                        return 0;
                    }
                    input->mutableDesc().alias = alias;
                    input->mutableDesc().deprecated = deprecated != 0;
                    input->setOptional(optional != 0);
                    break;
                }
                case detail::kPinRecordOutput:
                {
                    SinkPin* input = nullptr;
                    SourcePin* output = nullptr;
                    if(!EnsurePin(out, key, PinDirection::kOut, spec, &input, &output) || output == nullptr){
                        return 0;
                    }
                    output->mutableDesc().alias = alias;
                    output->mutableDesc().deprecated = deprecated != 0;
                    break;
                }
                case detail::kPinRecordLegacyProperty:
                {
                    // v1 帧把属性塞在引脚记录里：迁入属性表。v3 没有载荷槽，出现该类型即判畸形。
                    if(!has_pin_payload){
                        return 0;
                    }
                    auto* property = EnsureProperty(out, key, spec, alias);
                    if(property == nullptr){
                        return 0;
                    }
                    if(prop_size > 0 && property->loadBytes(prop_data, prop_size) == 0){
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
            if(!detail::ReadString(cur, left, binding.sink_key)){
                return 0;
            }
            if(!detail::ReadString(cur, left, binding.source_iid)){
                return 0;
            }
            if(!detail::ReadString(cur, left, binding.source_key)){
                return 0;
            }
            // v3 及更早的链接记录尾部还有 data_location（从未被消费），读取后丢弃。
            if(frame_version <= 3){
                uint32_t legacy_data_location = 0;
                if(!detail::ReadU32(cur, left, legacy_data_location)){
                    return 0;
                }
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
                    auto* property = EnsureProperty(out, prop_key, prop_spec, prop_alias);
                    if(property == nullptr){
                        return 0;
                    }
                    if(value_size > 0 && property->loadBytes(value_data, value_size) == 0){
                        return 0;
                    }
                }
                continue;
            }
            if(magic == detail::kChildProcessSegmentMagic){
                // v5 起子过程段已移到进程帧；旧帧里的子过程在此消费后丢弃（工具已不再持有子图容器）。
                uint8_t has_children = 0;
                if(!detail::ReadU8(cur, left, has_children)){
                    return 0;
                }
                if(has_children != 0){
                    std::string legacy_active_iid;
                    uint32_t child_count = 0;
                    if(!detail::ReadString(cur, left, legacy_active_iid) || !detail::ReadU32(cur, left, child_count)){
                        return 0;
                    }
                    if(child_count > detail::kMaxTreeNodes){
                        return 0;
                    }
                    for(uint32_t i = 0; i < child_count; ++i){
                        ConsBytePtr data = nullptr;
                        size_t data_size = 0;
                        if(!detail::ReadBytes(cur, left, data, data_size)){
                            return 0;
                        }
                    }
                    AGV_LOG_WARN("Dropped legacy child processes of tool:{} (children moved to process frame in v5)", out.iid_);
                }
                continue;
            }
            AGV_LOG_ERROR("Unknown tool frame segment magic:{:#x}, tool:{}", magic, out.iid_);
            return 0;
        }
        return size - left;
    }

}
