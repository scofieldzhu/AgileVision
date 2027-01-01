/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: agv_tool_plugin_manager.cpp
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
#include "agv_tool_plugin_manager.h"
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QJsonObject>
#include <QJsonValue>
#include <QVariantMap>
#include <filesystem>
#include "agile_vision/core/tool_factory.h"
#include "agv_tool_gui_interface.h"
#include "tool_view_model.h"

namespace agv::studio {

    namespace
    {
        std::string ResolveLocalizedText(const std::map<std::string, std::string>& variants, const QString& locale)
        {
            if(variants.empty()){
                return {};
            }
            std::string key = locale.trimmed().toStdString();
            for(char& ch : key){
                if(ch == '-'){
                    ch = '_';
                }
            }
            auto it = variants.find(key);
            if(it != variants.end()){
                return it->second;
            }
            const auto separator = key.find('_');
            if(separator != std::string::npos){
                it = variants.find(key.substr(0, separator));
                if(it != variants.end()){
                    return it->second;
                }
            }
            it = variants.find("en");
            if(it != variants.end()){
                return it->second;
            }
            return variants.begin()->second;
        }

        std::string ParseLocalizedText(const QJsonValue& value, const QString& locale,
            std::map<std::string, std::string>& variants)
        {
            if(!value.isObject()){
                return value.toString().toStdString();
            }
            const QJsonObject object = value.toObject();
            for(auto it = object.begin(); it != object.end(); ++it){
                if(it.value().isString()){
                    variants[it.key().toStdString()] = it.value().toString().toStdString();
                }
            }
            return ResolveLocalizedText(variants, locale);
        }

        void RefreshLocalizedText(const std::map<std::string, std::string>& variants, const QString& locale,
            std::string& text)
        {
            if(!variants.empty()){
                text = ResolveLocalizedText(variants, locale);
            }
        }

        void RefreshLocalizedInfo(AgvToolPluginInfo& info, const QString& locale)
        {
            RefreshLocalizedText(info.display_name_i18n, locale, info.display_name);
            RefreshLocalizedText(info.category_i18n, locale, info.category);
            RefreshLocalizedText(info.description_i18n, locale, info.description);
        }

        /// @brief tool.json 未提供 icon 时按 typeKey 回退到 AgvIcon 图标名；未知类型返回通用图标。
        std::string DefaultToolIcon(const std::string& type_key)
        {
            if(type_key == "image_source"){
                return "cam";
            }
            if(type_key == "logic_operator"){
                return "logic";
            }
            if(type_key == "condition_check"){
                return "check";
            }
            if(type_key == "condition_branch" || type_key == "string_branch"){
                return "branch";
            }
            if(type_key == "loop_process"){
                return "loop";
            }
            if(type_key == "break_loop"){
                return "stop";
            }
            if(type_key == "async_exec"){
                return "play";
            }
            if(type_key == "sync_exec"){
                return "refresh";
            }
            if(type_key == "wait_exec"){
                return "pause";
            }
            if(type_key == "make_text" || type_key == "string_operator"){
                return "text";
            }
            return "layers";
        }
    }

    AgvToolPluginManager::AgvToolPluginManager() = default;

    AgvToolPluginManager::~AgvToolPluginManager()
    {
        unload();
    }

    void AgvToolPluginManager::unload()
    {
        entries_.clear();
        tools_.clear();
        directory_.clear();
    }

    int AgvToolPluginManager::reload(const QString& directory, agv::core::ToolFactory* factory)
    {
        unload();
        return load(directory, factory);
    }

    bool AgvToolPluginManager::isLoaded(const QString& clsid) const
    {
        return get(clsid) != nullptr;
    }

    const AgvToolPluginInfo* AgvToolPluginManager::get(const QString& clsid) const
    {
        const std::string key = clsid.toStdString();
        for(const auto& info : tools_){
            if(info.clsid == key){
                return &info;
            }
        }
        return nullptr;
    }

    const AgvToolPluginInfo* AgvToolPluginManager::find(const QString& type_key) const
    {
        const std::string key = type_key.toStdString();
        for(const auto& info : tools_){
            if(info.type_key == key){
                return &info;
            }
        }
        return nullptr;
    }

    const AgvToolPluginInfo* AgvToolPluginManager::findByName(const QString& name) const
    {
        const std::string key = name.toStdString();
        for(const auto& info : tools_){
            if(info.display_name == key){
                return &info;
            }
        }
        return nullptr;
    }

    int AgvToolPluginManager::load(const QString& directory, agv::core::ToolFactory* factory)
    {
        unload();
        if(factory == nullptr){
            return 0;
        }
        const QDir plugin_dir(directory);
        if(!plugin_dir.exists()){
            return 0;
        }
        directory_ = plugin_dir.absolutePath();
        const QFileInfoList files = plugin_dir.entryInfoList(
            {QStringLiteral("*_gui*.dll"), QStringLiteral("*_gui*.so")}, QDir::Files, QDir::Name);
        for(const QFileInfo& file : files){
            auto loader = std::make_unique<QPluginLoader>(file.absoluteFilePath());
            // 插件 DLL 常驻进程：面板可能晚于管理器销毁，卸载 DLL 会让面板 vtable 悬垂。
            loader->setLoadHints(QLibrary::PreventUnloadHint);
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
            AgvToolPluginInfo info;
            info.clsid = tool_meta.value(QStringLiteral("clsid")).toString().toStdString();
            info.display_name = ParseLocalizedText(tool_meta.value(QStringLiteral("displayName")), locale_,
                info.display_name_i18n);
            info.category = ParseLocalizedText(tool_meta.value(QStringLiteral("category")), locale_, info.category_i18n);
            info.type_key = tool_meta.value(QStringLiteral("typeKey")).toString().toStdString();
            info.prefix = tool_meta.value(QStringLiteral("prefix")).toString().toStdString();
            info.description = ParseLocalizedText(tool_meta.value(QStringLiteral("description")), locale_,
                info.description_i18n);
            info.file_path = file.absoluteFilePath().toStdString();
            info.icon = tool_meta.value(QStringLiteral("icon")).toString().trimmed().toStdString();
            if(info.icon.empty()){
                info.icon = DefaultToolIcon(info.type_key);
            }
            if(info.clsid.empty() || info.type_key.empty()){
                continue;
            }
            const QString logic_name = tool_meta.value(QStringLiteral("logicFile")).toString();
            if(!logic_name.isEmpty()){
                const auto debug_path = std::filesystem::path(plugin_dir.absoluteFilePath(logic_name + QStringLiteral("_d.agvt")).toStdWString());
                const auto release_path = std::filesystem::path(plugin_dir.absoluteFilePath(logic_name + QStringLiteral(".agvt")).toStdWString());
                info.logic_loaded = factory->loadToolFile(debug_path) || factory->loadToolFile(release_path);
            }
            Entry entry;
            entry.file_path = file.absoluteFilePath();
            entry.loader = std::move(loader);
            entry.plugin = plugin;
            entry.qml_plugin = qobject_cast<agv::toolbox::ToolQmlPanel*>(entry.loader->instance());
            entry.info = info;
            entries_.push_back(std::move(entry));
            tools_.push_back(info);
        }
        return static_cast<int>(tools_.size());
    }

    bool AgvToolPluginManager::hasQmlPanel(const QString& clsid) const
    {
        const std::string key = clsid.toStdString();
        for(const auto& entry : entries_){
            if(entry.info.clsid == key){
                return entry.qml_plugin != nullptr;
            }
        }
        return false;
    }

    void AgvToolPluginManager::setLanguage(const QString& locale)
    {
        locale_ = locale;
        for(auto& entry : entries_){
            RefreshLocalizedInfo(entry.info, locale_);
            if(entry.plugin != nullptr){
                entry.plugin->setLanguage(locale);
            }
        }
        for(auto& info : tools_){
            RefreshLocalizedInfo(info, locale_);
        }
    }

    QQuickItem* AgvToolPluginManager::createQuickPanel(const QString& clsid, agv::toolbox::ToolViewModel* view_model, QQuickItem* parent)
    {
        const std::string key = clsid.toStdString();
        for(auto& entry : entries_){
            if(entry.info.clsid == key && entry.loader != nullptr){
                if(auto* qml_plugin = qobject_cast<agv::toolbox::ToolQmlPanel*>(entry.loader->instance())){
                    return qml_plugin->createQuickPanel(view_model, parent);
                }
            }
        }
        delete view_model;
        return nullptr;
    }

    QWidget* AgvToolPluginManager::createPanel(const QString& clsid, agv::toolbox::ToolViewModel* view_model, QWidget* parent)
    {
        const std::string key = clsid.toStdString();
        for(auto& entry : entries_){
            if(entry.info.clsid == key && entry.plugin != nullptr){
                return entry.plugin->createPanel(view_model, parent);
            }
        }
        delete view_model;
        return nullptr;
    }

    QVariantList AgvToolPluginManager::toVariantList() const
    {
        QVariantList list;
        for(const auto& info : tools_){
            QVariantMap map;
            map["group"] = QString::fromStdString(info.category);
            map["type"] = QString::fromStdString(info.type_key);
            map["name"] = QString::fromStdString(info.display_name);
            map["icon"] = QString::fromStdString(info.icon);
            map["prefix"] = QString::fromStdString(info.prefix);
            map["description"] = QString::fromStdString(info.description);
            map["clsid"] = QString::fromStdString(info.clsid);
            map["logicLoaded"] = info.logic_loaded;
            list.append(map);
        }
        return list;
    }

}
