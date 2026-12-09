/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_toolbox.cpp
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
#include "studio_toolbox.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QVariantMap>
#include <filesystem>
#include "agile_vision/core/tool_factory.h"
#include "agv_tool_gui_interface.h"

namespace agv::studio {

    ToolboxRegistry::ToolboxRegistry() = default;

    ToolboxRegistry::~ToolboxRegistry()
    {
        clear();
    }

    void ToolboxRegistry::clear()
    {
        entries_.clear();
        tools_.clear();
    }

    const PluginToolInfo* ToolboxRegistry::findByClsid(const std::string& clsid) const
    {
        for(const auto& info : tools_){
            if(info.clsid == clsid){
                return &info;
            }
        }
        return nullptr;
    }

    const PluginToolInfo* ToolboxRegistry::findByType(const std::string& type_key) const
    {
        for(const auto& info : tools_){
            if(info.type_key == type_key){
                return &info;
            }
        }
        return nullptr;
    }

    int ToolboxRegistry::load(const std::string& dir, agv::core::ToolFactory* factory)
    {
        clear();
        if(factory == nullptr){
            return 0;
        }
        const QDir plugin_dir(QString::fromStdString(dir));
        if(!plugin_dir.exists()){
            return 0;
        }
        const QFileInfoList files = plugin_dir.entryInfoList(
            {QStringLiteral("*_gui*.dll"), QStringLiteral("*_gui*.so")}, QDir::Files, QDir::Name);
        for(const QFileInfo& file : files){
            auto loader = std::make_unique<QPluginLoader>(file.absoluteFilePath());
            const QJsonObject loaded_meta = loader->metaData();
            if(loaded_meta.isEmpty()){
                continue;
            }
            auto* plugin = qobject_cast<agv::toolbox::ToolGuiPlugin*>(loader->instance());
            if(plugin == nullptr){
                continue;
            }
            const QJsonObject tool_meta = loaded_meta.value(QStringLiteral("MetaData")).toObject();
            if(tool_meta.isEmpty()){
                continue;
            }
            PluginToolInfo info;
            info.clsid = tool_meta.value(QStringLiteral("clsid")).toString().toStdString();
            info.display_name = tool_meta.value(QStringLiteral("displayName")).toString().toStdString();
            info.category = tool_meta.value(QStringLiteral("category")).toString().toStdString();
            info.type_key = tool_meta.value(QStringLiteral("typeKey")).toString().toStdString();
            info.prefix = tool_meta.value(QStringLiteral("prefix")).toString().toStdString();
            info.description = tool_meta.value(QStringLiteral("description")).toString().toStdString();
            if(info.clsid.empty() || info.type_key.empty()){
                continue;
            }
            const QString logic_name = tool_meta.value(QStringLiteral("logicFile")).toString();
            if(!logic_name.isEmpty()){
                const auto debug_path = std::filesystem::path(plugin_dir.absoluteFilePath(logic_name + QStringLiteral("_d.agvt")).toStdWString());
                const auto release_path = std::filesystem::path(plugin_dir.absoluteFilePath(logic_name + QStringLiteral(".agvt")).toStdWString());
                info.logic_loaded = factory->loadToolFile(debug_path) || factory->loadToolFile(release_path);
            }
            entries_.push_back(Entry{std::move(loader), plugin, info});
            tools_.push_back(info);
        }
        return static_cast<int>(tools_.size());
    }

    QVariantList ToolboxRegistry::toVariantList() const
    {
        QVariantList list;
        for(const auto& info : tools_){
            QVariantMap map;
            map["group"] = QString::fromStdString(info.category);
            map["type"] = QString::fromStdString(info.type_key);
            map["name"] = QString::fromStdString(info.display_name);
            map["prefix"] = QString::fromStdString(info.prefix);
            map["description"] = QString::fromStdString(info.description);
            map["clsid"] = QString::fromStdString(info.clsid);
            map["logicLoaded"] = info.logic_loaded;
            list.append(map);
        }
        return list;
    }

}
