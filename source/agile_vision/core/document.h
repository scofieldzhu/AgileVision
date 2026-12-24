/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: document.h  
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

#ifndef __agile_vision_core_document_h__
#define __agile_vision_core_document_h__

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/core/core_export.h"
#include "agile_vision/core/global_variable.h"

namespace agv::core {

    class Process;
    class ToolFactory;

    /// @brief 视觉方案文档（.agvflow）当前写入的文件格式版本。
    inline constexpr uint32_t kDocumentFormatVersion = 1;
    /// @brief 读取端支持的最早文档格式版本；旧版本由版本化迁移函数升级到当前模型。
    inline constexpr uint32_t kDocumentMinReadableVersion = 1;
    /// @brief 视觉方案文件扩展名。
    inline constexpr const char* kDocumentFileExtension = ".agvflow";

    /// @brief 视觉方案文档：拥有根 Process 树、全局变量列表与文档级元数据。
    /// @note 非线程安全；跨线程访问由调用方在外部同步。
    class AGV_CORE_API Document final
    {
    public:
        Document();
        explicit Document(std::unique_ptr<Process> root);
        ~Document();
        Document(const Document&) = delete;
        Document& operator=(const Document&) = delete;
        Document(Document&&) noexcept;
        Document& operator=(Document&&) noexcept;

        /// @brief 非拥有访问器：根流程对象由 Document 持有，生命周期随 Document。
        Process* root()const{ return root_.get(); }
        /// @brief 交出根流程所有权；此后 root() 返回 nullptr。
        std::unique_ptr<Process> takeRoot();
        /// @brief 替换根流程对象（nullptr 清空，序列化将被拒绝）。
        void setRoot(std::unique_ptr<Process> root);

        const std::string& name()const{ return name_; }
        void setName(const std::string& name);
        const std::string& version()const{ return version_; }
        void setVersion(const std::string& version);
        const std::string& description()const{ return description_; }
        void setDescription(const std::string& description);

        std::vector<GlobalVariable>& globalVariables(){ return global_variables_; }
        const std::vector<GlobalVariable>& globalVariables()const{ return global_variables_; }
        void setGlobalVariables(const std::vector<GlobalVariable>& variables);
        void addGlobalVariable(const GlobalVariable& variable);

        /// @brief 文档帧：元数据、全局变量列表、根 Process 拓扑帧依次写入。
        ByteBuffer serializeToBytes()const;
        /// @brief 从文档帧加载并整体替换当前内容；失败时保持原内容不变。返回消费字节数，失败返回 0。
        size_t loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory = nullptr);
        /// @brief 写入 .agvflow 文件。
        bool saveToFile(const std::filesystem::path& path)const;
        /// @brief 从 .agvflow 文件加载；factory 为空时只能复用已存在的同 iid 工具（加载使用全新根，通常需要 factory）。
        bool loadFromFile(const std::filesystem::path& path, ToolFactory* factory = nullptr);

    private:
        std::unique_ptr<Process> root_;
        std::vector<GlobalVariable> global_variables_;
        std::string name_;
        std::string version_;
        std::string description_;
    };

}

#endif
