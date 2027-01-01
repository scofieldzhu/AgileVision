/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: agv_tool_plugin_manager.h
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
#ifndef __agv_tool_plugin_manager_h__
#define __agv_tool_plugin_manager_h__

#include <QPluginLoader>
#include <QString>
#include <QVariantList>
#include <map>
#include <memory>
#include <string>
#include <vector>

class QWidget;
class QQuickItem;

namespace agv::core {
    class Tool;
    class ToolFactory;
}

namespace agv::toolbox {
    class ToolGuiPlugin;
    class ToolQmlPanel;
    class ToolViewModel;
}

namespace agv::studio {

    /// @brief 一个工具插件的元信息：来自 GUI 插件内嵌的 tool.json。
    struct AgvToolPluginInfo
    {
        std::string clsid;
        std::string display_name;
        std::string category;
        std::string type_key;
        std::string prefix;
        /// @brief 工具功能图标名（AgvUiKit AgvIcon 图标表中的名称），来自 tool.json 的 icon，缺省按 typeKey 回退。
        std::string icon;
        std::string description;
        std::string file_path;
        bool logic_loaded = false;
        /// @brief tool.json 中 displayName/category/description 的 locale→文本映射；旧版纯字符串时为空。
        std::map<std::string, std::string> display_name_i18n;
        std::map<std::string, std::string> category_i18n;
        std::map<std::string, std::string> description_i18n;
    };

    /// @brief 工具插件管理器：管理指定目录下的所有工具 GUI 插件对象。
    /// 职责：加载 / 卸载 / 重载、遍历、按 clsid / typeKey / 名称查找、创建面板、导出 QML 列表。
    class AgvToolPluginManager
    {
    public:
        AgvToolPluginManager();
        ~AgvToolPluginManager();
        AgvToolPluginManager(const AgvToolPluginManager&) = delete;
        AgvToolPluginManager& operator=(const AgvToolPluginManager&) = delete;

        /// @brief 扫描目录下所有工具 GUI 插件并加载；返回成功登记的工具数（目录不存在或无插件返回 0）。
        int load(const QString& directory, agv::core::ToolFactory* factory);
        /// @brief 卸载全部插件对象。
        void unload();
        /// @brief 重新加载（unload + load）。
        int reload(const QString& directory, agv::core::ToolFactory* factory);

        int count() const{ return static_cast<int>(tools_.size()); }
        bool isEmpty() const{ return tools_.empty(); }
        QString directory() const{ return directory_; }
        bool isLoaded(const QString& clsid) const;
        const std::vector<AgvToolPluginInfo>& tools() const{ return tools_; }

        /// @brief 按 clsid 获取工具信息。
        const AgvToolPluginInfo* get(const QString& clsid) const;
        /// @brief 按 typeKey 查找工具信息。
        const AgvToolPluginInfo* find(const QString& type_key) const;
        /// @brief 按显示名查找工具信息。
        const AgvToolPluginInfo* findByName(const QString& name) const;

        /// @brief 用 ViewModel 创建指定工具的 GUI 面板；返回的面板由调用方拥有。
        /// view_model 所有权随调用转移：无论是否成功创建面板，本函数返回后都由管理器或插件接管并负责释放。
        /// 插件 DLL 设置了 PreventUnloadHint 常驻进程，因此面板可安全晚于管理器销毁。
        QWidget* createPanel(const QString& clsid, agv::toolbox::ToolViewModel* view_model, QWidget* parent = nullptr);
        /// @brief 用 ViewModel 创建 QML 面板（插件未实现 ToolQmlPanel 时返回 nullptr）；view_model 所有权同 createPanel。
        QQuickItem* createQuickPanel(const QString& clsid, agv::toolbox::ToolViewModel* view_model, QQuickItem* parent);
        /// @brief 通知所有插件切换界面语言（locale 如 "zh_CN"）。
        void setLanguage(const QString& locale);
        /// @brief 该插件是否提供 QML 面板（自带标题栏）。
        bool hasQmlPanel(const QString& clsid) const;

        /// @brief QML 工具箱数据：key 为 group/type/name/prefix/description/clsid/logicLoaded。
        QVariantList toVariantList() const;

    private:
        struct Entry
        {
            QString file_path;
            std::unique_ptr<QPluginLoader> loader;
            agv::toolbox::ToolGuiPlugin* plugin = nullptr;
            agv::toolbox::ToolQmlPanel* qml_plugin = nullptr;
            AgvToolPluginInfo info;
        };
        std::vector<Entry> entries_;
        std::vector<AgvToolPluginInfo> tools_;
        QString directory_;
        QString locale_ = QStringLiteral("en");
    };

}

#endif
