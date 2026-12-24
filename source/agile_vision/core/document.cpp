/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: document.cpp  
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

#include "document.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/basic/str_util.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/serialization_frame.h"
#include "agile_vision/core/tool_factory.h"
#include "agile_vision/core/topology_codec.h"
#include <fstream>
#include <system_error>

namespace agv::core {

    namespace {
        constexpr uint32_t kMaxDocumentGlobalVariables = 4096;
        constexpr size_t kMaxDocumentFileBytes = detail::kMaxFrameBytes + agv::detail::kPortableHeaderSize;

        struct ParsedDocument
        {
            std::string name;
            std::string version;
            std::string description;
            std::vector<GlobalVariable> globals;
            std::unique_ptr<Process> root;
        };

        // v1 是当前唯一的文档格式。后续新增 v2 时在此追加 ReadDocumentV2Payload；
        // 旧版本只读并转换为当前 Document 模型，不改变写入端版本。
        bool ReadDocumentV1Payload(ConsBytePtr& cur, size_t& left, ToolFactory* factory, ParsedDocument& out)
        {
            if(!detail::ReadString(cur, left, out.name)
                || !detail::ReadString(cur, left, out.version)
                || !detail::ReadString(cur, left, out.description)){
                return false;
            }
            uint32_t global_count = 0;
            if(!detail::ReadU32(cur, left, global_count) || global_count > kMaxDocumentGlobalVariables){
                return false;
            }
            out.globals.reserve(global_count);
            for(uint32_t i = 0; i < global_count; ++i){
                ConsBytePtr data = nullptr;
                size_t data_size = 0;
                if(!detail::ReadBytes(cur, left, data, data_size)){
                    return false;
                }
                GlobalVariable variable(GlobalVariable::DT_BOOLEAN);
                if(variable.loadBytes(data, data_size) != data_size){
                    return false;
                }
                out.globals.push_back(std::move(variable));
            }
            ConsBytePtr root_data = nullptr;
            size_t root_size = 0;
            if(!detail::ReadBytes(cur, left, root_data, root_size) || left != 0){
                return false;
            }
            // Document v1 的兼容矩阵只包含当前拓扑版本；旧拓扑帧在 DataSpec 布局变化后不可安全转换。
            if(root_size < agv::detail::kPortableHeaderSize){
                return false;
            }
            ConsBytePtr topology_cur = root_data;
            size_t topology_left = root_size;
            uint32_t topology_payload_size = 0;
            uint32_t topology_version = 0;
            if(!detail::ReadFrameHeader(topology_cur, topology_left, detail::kProcessFrameMagic, topology_payload_size, &topology_version)
                || topology_version != detail::kTopologyVersion || topology_payload_size != topology_left){
                return false;
            }
            out.root = std::make_unique<Process>(agv::NewUid());
            return out.root->loadBytes(root_data, root_size, factory) == root_size;
        }
    }

    Document::Document()
        :root_(std::make_unique<Process>(agv::NewUid())),
         name_("Untitled"),
         version_("1.0")
    {
    }

    Document::Document(std::unique_ptr<Process> root)
        :root_(std::move(root)),
         name_("Untitled"),
         version_("1.0")
    {
    }

    Document::~Document() = default;
    Document::Document(Document&&) noexcept = default;
    Document& Document::operator=(Document&&) noexcept = default;

    std::unique_ptr<Process> Document::takeRoot()
    {
        return std::move(root_);
    }

    void Document::setRoot(std::unique_ptr<Process> root)
    {
        root_ = std::move(root);
    }

    void Document::setName(const std::string& name)
    {
        name_ = name;
    }

    void Document::setVersion(const std::string& version)
    {
        version_ = version;
    }

    void Document::setDescription(const std::string& description)
    {
        description_ = description;
    }

    void Document::setGlobalVariables(const std::vector<GlobalVariable>& variables)
    {
        global_variables_ = variables;
    }

    void Document::addGlobalVariable(const GlobalVariable& variable)
    {
        global_variables_.push_back(variable);
    }

    ByteBuffer Document::serializeToBytes() const
    {
        if(root_ == nullptr){
            return ByteBuffer();
        }
        if(global_variables_.size() > kMaxDocumentGlobalVariables){
            return ByteBuffer();
        }
        const ByteBuffer root_bytes = root_->serializeToBytes();
        if(root_bytes.empty() || root_bytes.size() > detail::kMaxFieldBytes){
            return ByteBuffer();
        }

        ByteBuffer payload;
        detail::WriteString(payload, name_);
        detail::WriteString(payload, version_);
        detail::WriteString(payload, description_);
        detail::WriteU32(payload, static_cast<uint32_t>(global_variables_.size()));
        for(const auto& variable : global_variables_){
            const ByteBuffer variable_bytes = variable.serializeToBytes();
            if(variable_bytes.empty() || variable_bytes.size() > detail::kMaxFieldBytes){
                return ByteBuffer();
            }
            detail::WriteBytes(payload, variable_bytes.data(), variable_bytes.size());
        }
        detail::WriteBytes(payload, root_bytes.data(), root_bytes.size());
        if(payload.size() > detail::kMaxFrameBytes){
            return ByteBuffer();
        }

        ByteBuffer out;
        agv::detail::WriteFrameHeader(out, detail::kDocumentFrameMagic, kDocumentFormatVersion, static_cast<uint32_t>(payload.size()));
        agv::detail::AppendBytes(out, payload);
        return out;
    }

    size_t Document::loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory)
    {
        if(buffer == nullptr || size < agv::detail::kPortableHeaderSize){
            return 0;
        }
        ConsBytePtr cur = buffer;
        size_t left = size;
        uint32_t payload_size = 0;
        uint32_t frame_version = 0;
        if(!agv::detail::ReadFrameHeader(cur, left, detail::kDocumentFrameMagic,
            kDocumentMinReadableVersion, kDocumentFormatVersion, payload_size, &frame_version, detail::kMaxFrameBytes)){
            return 0;
        }
        if(payload_size != left){
            return 0;
        }
        ParsedDocument parsed;
        bool loaded = false;
        switch(frame_version){
            case 1:
                loaded = ReadDocumentV1Payload(cur, left, factory, parsed);
                break;
            default:
                break;
        }
        if(!loaded || left != 0){
            return 0;
        }
        root_ = std::move(parsed.root);
        name_ = std::move(parsed.name);
        version_ = std::move(parsed.version);
        description_ = std::move(parsed.description);
        global_variables_ = std::move(parsed.globals);
        return agv::detail::kPortableHeaderSize + payload_size;
    }

    bool Document::saveToFile(const std::filesystem::path& path) const
    {
        const ByteBuffer bytes = serializeToBytes();
        if(bytes.empty()){
            return false;
        }
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if(!out){
            return false;
        }
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.flush();
        return out.good();
    }

    bool Document::loadFromFile(const std::filesystem::path& path, ToolFactory* factory)
    {
        std::error_code ec;
        const auto file_size = std::filesystem::file_size(path, ec);
        if(ec || file_size == 0 || file_size > kMaxDocumentFileBytes){
            return false;
        }
        std::ifstream in(path, std::ios::binary);
        if(!in){
            return false;
        }
        ByteBuffer bytes(static_cast<size_t>(file_size));
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if(in.gcount() != static_cast<std::streamsize>(bytes.size())){
            return false;
        }
        return loadBytes(bytes.data(), bytes.size(), factory) == bytes.size();
    }

}
