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

#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <vector>
#include <QByteArray>
#include "agile_vision/core/engine.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool_factory.h"
#include "studio_schema.h"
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

    /// @brief 一帧演示结果；由工具沿拓扑序写入，UI 只读。
    struct FrameResult
    {
        int frame = 0;
        bool ok = true;
        double score = 0.0;
        int x = 0;
        int y = 0;
        int defects = 0;
        double width = 12.04;
        double elapsed_ms = 23.4;
        bool valid = false;
    };

    /// @brief 串联一帧内各工具产出的共享账本：capture 起帧、locate/measure/defect 填值、
    /// logic 汇总判定、output 收尾。真实视觉项目里这些值来自算法与设备，这里用确定性随机模拟。
    class FrameSimulator
    {
    public:
        void beginFrame();
        void finishFrame();
        void onLocate();
        void onMeasure();
        void onDefect();
        void onLogic();
        FrameResult result() const;

    private:
        double nextUnit();

        mutable std::mutex mutex_;
        FrameResult result_;
        int frame_counter_ = 1284;
        std::mt19937 rng_{20261205u};
    };

    /// @brief 工作台文档：拥有一个工程根 Process（其子过程即画布上的“流程”）与一个独立 Engine。
    /// 节点是 Process 里的 Tool，连线是 SinkPin 绑定；保存/打开走根 Process 的拓扑序列化。
    class StudioDocument
    {
    public:
        StudioDocument();
        ~StudioDocument();
        StudioDocument(const StudioDocument&) = delete;
        StudioDocument& operator=(const StudioDocument&) = delete;

        /// @brief 构建演示工程（多条示例流程与节点），仅用于自检与回归，不作为启动默认工程。
        void buildDemoProject();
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

        agv::core::Process* currentProcess() const;
        agv::core::Process* process() const;
        std::vector<agv::core::Tool*> tools() const;
        agv::core::Tool* findTool(const std::string& iid) const;
        agv::core::Tool* createTool(const ToolSchema& schema, const std::string& iid, int x, int y);
        agv::core::Tool* addTool(const ToolSchema& schema, int x, int y);
        void removeTool(const std::string& iid);
        bool connectTools(const std::string& from_id, const std::string& to_id);
        bool connectPins(const std::string& from_id, const std::string& from_pin,
            const std::string& to_id, const std::string& to_pin);
        void disconnectPins(const std::string& to_id, const std::string& to_pin);
        void disconnectTools(const std::string& from_id, const std::string& to_id);
        bool runFrame();
        FrameResult lastFrame() const;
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

    private:
        void initializeFactory();
        void connectByIndexPins(int from_index, const std::string& from_pin, int to_index, const std::string& to_pin);
        agv::core::Process* processAt(int index) const;
        agv::core::Process* appendFlow(const std::string& name);
        void ensureFlowMeta();

        FrameSimulator simulator_;
        agv::core::ToolFactory factory_;
        AgvToolPluginManager toolbox_;
        agv::core::Engine engine_{2};
        agv::core::Process project_root_{"project"};
        std::map<std::string, FlowMeta> flow_meta_;
        SchemeMeta scheme_meta_;
        int current_flow_ = 0;
        int flow_seed_ = 0;
        int iid_seed_ = 0;
    };

}

#endif
