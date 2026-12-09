/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_toolbox.h
 *   Copyright (c) 2026 scofieldzhu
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
#ifndef __studio_toolbox_h__
#define __studio_toolbox_h__

#include <QPluginLoader>
#include <QVariantList>
#include <memory>
#include <string>
#include <vector>

namespace agv::core {
    class ToolFactory;
}

namespace agv::toolbox {
    class ToolGuiPlugin;
}

namespace agv::studio {

    /// @brief 一个工具插件的元信息：来自 GUI 插件内嵌的 tool.json。
    struct PluginToolInfo
    {
        std::string clsid;
        std::string display_name;
        std::string category;
        std::string type_key;
        std::string prefix;
        std::string description;
        bool logic_loaded = false;
    };

    /// @brief 工具箱插件管理器（Qt 插件管理器）：扫描 agv_toolbox 的 GUI 插件，
    /// 从 QPluginLoader::metaData() 的 "MetaData"（即 tool.json）读取工具描述，
    /// 并通过 ToolFactory 加载对应逻辑 .agvt 插件。
    class ToolboxRegistry
    {
    public:
        ToolboxRegistry();
        ~ToolboxRegistry();
        ToolboxRegistry(const ToolboxRegistry&) = delete;
        ToolboxRegistry& operator=(const ToolboxRegistry&) = delete;

        /// @brief 扫描目录下所有 *gui*.dll 插件并加载；返回成功登记的工具数。
        int load(const std::string& dir, agv::core::ToolFactory* factory);
        const std::vector<PluginToolInfo>& tools() const{ return tools_; }
        const PluginToolInfo* findByClsid(const std::string& clsid) const;
        const PluginToolInfo* findByType(const std::string& type_key) const;

        /// @brief QML 工具箱数据：key 为 group/type/name/prefix/description。
        QVariantList toVariantList() const;
        void clear();

    private:
        struct Entry
        {
            std::unique_ptr<QPluginLoader> loader;
            agv::toolbox::ToolGuiPlugin* plugin = nullptr;
            PluginToolInfo info;
        };
        std::vector<Entry> entries_;
        std::vector<PluginToolInfo> tools_;
    };

}

#endif
