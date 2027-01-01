/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_document.h  
 *   Copyright (c) 2024-2024 scofieldzhu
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

#ifndef __studio_document_h__
#define __studio_document_h__

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QVariantList>
#include <QString>
#include "agile_vision/core/engine.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool_factory.h"
#include "agv_tool_plugin_manager.h"

class QWidget;
class QQuickItem;

namespace agv::core {
    class Process;
    class Tool;
}

namespace agv::studio {

    /// @brief 流程级元数据（画布流程列表/流程属性面板）：随工程保存，不属于 Tool 属性。
    struct FlowMeta
    {
        std::string version{"v1.0"};
        std::string mode{"Continuous Run"};
        std::string desc;
        int retry = 2;
        bool timeout = true;
    };

    /// @brief 方案级元数据（方案属性面板）：流程统计由文档实时汇总，不在此结构中。
    struct SchemeMeta
    {
        std::string name{"AGV Vision Inspection Scheme"};
        std::string version{"V1.0"};
        std::string desc{"Connector / Appearance / Dimension integrated inspection"};
        std::string created;
        std::string pc_ip{"192.168.1.10"};
        std::string plc_ip{"192.168.1.20"};
        int port = 502;
        int slave_id = 1;
        int cycle = 120;
        bool auto_save = true;
    };

    /// @brief 工作台文档：拥有一个工程根 Process（其子过程即画布上的“流程”）与一个独立 Engine。
    /// 节点是插件工厂创建的 Tool，连线是 SinkPin 绑定；保存/打开走根 Process 的拓扑序列化。
    class StudioDocument
    {
    public:
        StudioDocument();
        ~StudioDocument();
        StudioDocument(const StudioDocument&) = delete;
        StudioDocument& operator=(const StudioDocument&) = delete;

        /// @brief 构建空工程：仅保留一条空流程，不预置任何工具与连线。
        void buildBlankProject();
        void clear();

        int flowCount() const;
        int currentFlowIndex() const{ return current_flow_; }
        std::string flowName(int index) const;
        int flowNodeCount(int index) const;
        int flowEdgeCount(int index) const;
        int totalToolCount() const;
        bool setCurrentFlow(int index);
        int createFlow(const std::string& name);
        bool deleteFlow(int index);
        void setFlowName(int index, const std::string& name);

        const SchemeMeta& schemeMeta() const{ return scheme_meta_; }
        void setSchemeMeta(const SchemeMeta& meta);
        void resetSchemeMeta();
        FlowMeta flowMeta(int index) const;
        void setFlowMeta(int index, const FlowMeta& meta);
        void resetFlowMeta(int index);

        // ---- 用户界面编辑（运行画面控件模型，随工程 JSON 元数据头保存） ----
        QVariantList uiControls() const{ return ui_controls_; }
        QString uiScreenBg() const{ return ui_screen_bg_; }
        void setUiScreenBg(const QString& color);
        void resetUiScreen();
        QString addUiControl(const QString& type, int x, int y, int w, int h);
        void updateUiControlProperty(const QString& id, const QString& key, const QVariant& value);
        void updateUiControlGeometry(const QString& id, int x, int y, int w, int h);
        void deleteUiControl(const QString& id);
        void bringUiControlToFront(const QString& id);
        void sendUiControlToBack(const QString& id);

        agv::core::Process* currentProcess() const;
        agv::core::Process* process() const;
        std::vector<agv::core::Tool*> tools() const;
        agv::core::Tool* findTool(const std::string& iid) const;
        void removeTool(const std::string& iid);
        bool connectTools(const std::string& from_id, const std::string& to_id);
        bool connectPins(const std::string& from_id, const std::string& from_pin,
            const std::string& to_id, const std::string& to_pin);
        void disconnectPins(const std::string& to_id, const std::string& to_pin);
        void disconnectTools(const std::string& from_id, const std::string& to_id);
        bool runFrame();
        QByteArray serialize() const;
        bool load(const QByteArray& data);
        std::string uniqueName(const std::string& prefix) const;

        // ---- 工具箱插件（agv_toolbox）----
        void loadToolboxPlugins(const QString& dir);
        QVariantList pluginToolsVariant() const;
        const AgvToolPluginInfo* findPluginByType(const std::string& type_key) const;
        const AgvToolPluginInfo* findPluginByClsid(const std::string& clsid) const;
        agv::core::Tool* addPluginTool(const std::string& clsid, const std::string& prefix, const std::string& title, int x, int y);
        /// @brief 为插件工具创建 GUI 面板（非插件工具或未注册时返回 nullptr）。
        QWidget* createPluginPanel(const QString& clsid, agv::core::Tool* tool, QWidget* parent);
        /// @brief 为插件工具创建 QML 面板（插件未实现 ToolQmlPanel 时返回 nullptr）。
        QQuickItem* createPluginQuickPanel(const QString& clsid, agv::core::Tool* tool, QQuickItem* parent);
        /// @brief 通知工具箱插件切换界面语言。
        void setLanguage(const QString& locale);
        /// @brief 该插件是否提供 QML 面板（自带标题栏）。
        bool pluginHasQmlPanel(const QString& clsid) const;
        /// @brief 注册工具实例名变更回调（插件面板经 ToolViewModel 改名成功后触发）。
        using ToolNameChangedHandler = std::function<void()>;
        void setToolNameChangedHandler(ToolNameChangedHandler handler)
        {
            tool_name_changed_handler_ = std::move(handler);
        }

    private:
        agv::core::Process* processAt(int index) const;
        agv::core::Process* appendFlow(const std::string& name);
        void ensureFlowMeta();
        QVariantMap makeUiControl(const QString& id, const QString& type, int x, int y, int w, int h, int z,
            const QVariantMap& prop) const;
        QVariantMap defaultUiProps(const QString& type) const;
        int nextUiZ() const;

        agv::core::ToolFactory factory_;
        AgvToolPluginManager toolbox_;
        agv::core::Engine engine_{2};
        agv::core::Process project_root_{"project"};
        std::map<std::string, FlowMeta> flow_meta_;
        SchemeMeta scheme_meta_;
        int current_flow_ = 0;
        int flow_seed_ = 0;
        int iid_seed_ = 0;
        QVariantList ui_controls_;
        QString ui_screen_bg_{QStringLiteral("#F3F5F6")};
        ToolNameChangedHandler tool_name_changed_handler_;
    };

}

#endif
