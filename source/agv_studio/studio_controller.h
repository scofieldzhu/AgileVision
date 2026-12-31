/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_controller.h  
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

#ifndef __studio_controller_h__
#define __studio_controller_h__

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <memory>
#include "studio_document.h"

namespace agv::core {
    class Tool;
}

class QWidget;
class QQuickItem;

namespace agv::studio {

    /// @brief QML 侧的文档门面：把 AGV 的 Process/Tool 拓扑投影成节点、连线与参数，
    /// 并把画布编辑动作翻译回框架 API。界面不直接持有任何 core 对象。
    class StudioController final : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList nodes READ nodes NOTIFY nodesChanged)
        Q_PROPERTY(QVariantList edges READ edges NOTIFY edgesChanged)
        Q_PROPERTY(QVariantList paramFields READ paramFields NOTIFY paramsChanged)
        /// @brief 运行时输出值：键为 "工具iid|引脚key"，值为执行后的引脚数据快照。
        Q_PROPERTY(QVariantMap outputValues READ outputValues NOTIFY outputValuesChanged)
        /// @brief 当前选中工具的输出引脚描述（key/name/type），供属性面板展示运行值。
        Q_PROPERTY(QVariantList selectedOutputs READ selectedOutputs NOTIFY selectedChanged)
        Q_PROPERTY(QVariantMap selectedTool READ selectedTool NOTIFY selectedChanged)
        Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectedChanged)
        Q_PROPERTY(QString selectedEdge READ selectedEdge NOTIFY selectedEdgeChanged)
        Q_PROPERTY(int paramTab READ paramTab NOTIFY tabChanged)
        Q_PROPERTY(QVariantMap frame READ frame NOTIFY frameChanged)
        Q_PROPERTY(QVariantList flows READ flows NOTIFY flowsChanged)
        Q_PROPERTY(int currentFlow READ currentFlowIndex NOTIFY flowsChanged)
        Q_PROPERTY(QVariantMap scheme READ scheme NOTIFY schemeChanged)
        Q_PROPERTY(QVariantMap flowMeta READ flowMeta NOTIFY flowMetaChanged)
        Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged)
        Q_PROPERTY(bool running READ running NOTIFY runningChanged)
        Q_PROPERTY(QString runState READ runState NOTIFY runStateChanged)
        /// @brief 执行态机：ready / single / looping，供按钮配色、流程切换守卫与复位使用。
        Q_PROPERTY(QString runMode READ runMode NOTIFY runModeChanged)
        Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
        Q_PROPERTY(QString projectName READ projectName NOTIFY projectChanged)
        Q_PROPERTY(QString projectPath READ projectPath NOTIFY projectChanged)
        Q_PROPERTY(QVariantList toolbox READ toolbox NOTIFY toolboxChanged)
        Q_PROPERTY(bool pluginPanelAvailable READ pluginPanelAvailable NOTIFY selectedChanged)
        Q_PROPERTY(bool pluginPanelHasOwnHeader READ pluginPanelHasOwnHeader NOTIFY selectedChanged)
        Q_PROPERTY(QVariantList uiControls READ uiControls NOTIFY uiControlsChanged)
        Q_PROPERTY(QString uiScreenBg READ uiScreenBg NOTIFY uiScreenBgChanged)
        /// @brief Body 工作区模式：flow（流程编辑）/ ui（界面编辑），二者互斥。
        Q_PROPERTY(QString uiMode READ uiMode NOTIFY uiModeChanged)
        /// @brief 界面语言：zh_CN（默认中文）/ en（英文源文）。
        Q_PROPERTY(QString uiLanguage READ uiLanguage NOTIFY uiLanguageChanged)

    public:
        explicit StudioController(QObject* parent = nullptr);
        ~StudioController() override;

        QVariantList nodes() const;
        QVariantList edges() const;
        QVariantList paramFields() const;
        QVariantMap outputValues() const;
        QVariantList selectedOutputs() const;
        QVariantMap selectedTool() const;
        QString selectedId() const{ return selected_id_; }
        QString selectedEdge() const{ return selected_edge_; }
        int paramTab() const{ return param_tab_; }
        QVariantMap frame() const;
        QVariantList flows() const;
        int currentFlowIndex() const;
        QVariantMap scheme() const;
        QVariantMap flowMeta() const;
        QVariantMap stats() const;
        bool running() const{ return running_; }
        QString runState() const{ return run_state_; }
        QString runMode() const{ return run_mode_; }
        bool dirty() const{ return dirty_; }
        QString projectName() const{ return project_name_; }
        QString projectPath() const{ return project_path_; }
        QVariantList toolbox() const;
        /// @brief 当前选中的工具是否有 GUI 插件面板（已注册的插件工具）。
        bool pluginPanelAvailable() const;
        /// @brief 当前插件面板是否自带标题栏（QML 面板）。
        bool pluginPanelHasOwnHeader() const;
        QVariantList uiControls() const;
        QString uiScreenBg() const;
        QString uiMode() const{ return ui_mode_; }

        Q_INVOKABLE void selectNode(const QString& id);
        Q_INVOKABLE void selectEdge(const QString& id);
        Q_INVOKABLE void deleteSelectedEdge();
        Q_INVOKABLE bool connectPins(const QString& fromId, const QString& fromPin,
            const QString& toId, const QString& toPin);
        Q_INVOKABLE void moveNode(const QString& id, int x, int y);
        Q_INVOKABLE void addTool(const QString& type, const QString& title, const QString& prefix, int x, int y);
        Q_INVOKABLE void loadToolbox();
        /// @brief 为当前选中的插件工具创建 GUI 面板（未注册插件返回 nullptr）。
        QWidget* createSelectedPluginPanel(QWidget* parent);
        /// @brief 为当前选中的插件工具创建 QML 面板（未实现 ToolQmlPanel 时返回 nullptr）。
        QQuickItem* createSelectedPluginQuickPanel(QQuickItem* parent);
        /// @brief 通知工具箱插件切换界面语言（locale 如 "zh_CN"）。
        Q_INVOKABLE void setLanguage(const QString& locale);
        /// @brief 当前界面语言（zh_CN / en）。
        QString uiLanguage() const{ return ui_language_; }
        /// @brief 在中文与英文之间切换整个 Studio 界面语言。
        Q_INVOKABLE void toggleUiLanguage();
        /// @brief 由宿主在翻译器装卸完成后确认语言状态并通知工具箱插件。
        void confirmUiLanguage(const QString& locale);
        Q_INVOKABLE void deleteSelected();
        Q_INVOKABLE void autoLayout(int columns);
        Q_INVOKABLE void switchFlow(int index);
        Q_INVOKABLE void clearSelection();
        Q_INVOKABLE void setSchemeValue(const QString& key, const QVariant& value);
        Q_INVOKABLE void setFlowMetaValue(const QString& key, const QVariant& value);
        Q_INVOKABLE void resetScheme();
        Q_INVOKABLE void resetFlowMeta();
        Q_INVOKABLE void applyScheme();
        Q_INVOKABLE void applyFlowMeta();
        Q_INVOKABLE void createFlow();
        Q_INVOKABLE void deleteFlow();
        Q_INVOKABLE void setParamTab(int tab);
        Q_INVOKABLE void setParamValue(const QString& key, const QVariant& value);
        Q_INVOKABLE void resetParams();
        Q_INVOKABLE void applyParams();
        /// @brief 单次执行：提交一帧，完成后自动回到就绪态。
        Q_INVOKABLE void runOnce();
        /// @brief 循环执行：在循环态与就绪态之间切换，底层用 Engine 的循环接口。
        Q_INVOKABLE void toggleLoop();
        Q_INVOKABLE void stopRun();
        Q_INVOKABLE void newProject();
        Q_INVOKABLE bool saveProject(const QString& path);
        Q_INVOKABLE bool openProject(const QString& path);
        Q_INVOKABLE QVariantMap nodeById(const QString& id) const;
        Q_INVOKABLE void notify(const QString& text);
        Q_INVOKABLE void setUiMode(const QString& mode);
        Q_INVOKABLE void setUiScreenBg(const QString& color);
        Q_INVOKABLE QString addUiControl(const QString& type, int x, int y, int w, int h);
        Q_INVOKABLE void updateUiControlProperty(const QString& id, const QString& key, const QVariant& value);
        Q_INVOKABLE void updateUiControlGeometry(const QString& id, int x, int y, int w, int h);
        Q_INVOKABLE void deleteUiControl(const QString& id);
        Q_INVOKABLE void bringUiControlToFront(const QString& id);
        Q_INVOKABLE void sendUiControlToBack(const QString& id);
        Q_INVOKABLE void resetUiScreen();

    signals:
        void nodesChanged();
        void edgesChanged();
        void selectedChanged();
        void selectedEdgeChanged();
        void paramsChanged();
        void outputValuesChanged();
        void toolboxChanged();
        void tabChanged();
        void frameChanged();
        void flowsChanged();
        void schemeChanged();
        void flowMetaChanged();
        void statsChanged();
        void runningChanged();
        void runStateChanged();
        void runModeChanged();
        void dirtyChanged();
        void projectChanged();
        void toastRequested(const QString& text);
        void uiControlsChanged();
        void uiScreenBgChanged();
        void uiModeChanged();
        void uiLanguageChanged();
        /// @brief 请求宿主装卸 QTranslator 并重新翻译 QML 绑定。
        void uiLanguageChangeRequested(const QString& locale);

    private slots:
        void advanceFrame();

    private:
        agv::core::Tool* selectedToolPtr() const;
        void markDirty();
        void emitDocumentChanged();
        void resetRunStats();
        void setRunMode(const QString& mode);
        bool canSwitchFlow() const;

        StudioDocument document_;
        bool scheme_view_ = false;
        QString selected_id_;
        QString selected_edge_;
        int param_tab_ = 0;
        bool running_ = false;
        bool dirty_ = true;
        QString run_state_ = QStringLiteral("Ready");
        QString run_mode_ = QStringLiteral("Ready");
        QString project_name_ = QStringLiteral("Connector Inspection");
        QString project_path_;
        int frame_no_ = 1284;
        int count_ok_ = 1256;
        int count_ng_ = 28;
        bool last_ok_ = true;
        double last_score_ = 0.97;
        int last_x_ = 326;
        int last_y_ = 142;
        int last_defects_ = 1;
        double last_elapsed_ms_ = 23.4;
        bool frame_valid_ = true;
        QTimer tick_timer_;
        QTimer* single_reset_timer_ = nullptr;
        QString ui_mode_{QStringLiteral("flow")};
        QString ui_language_{QStringLiteral("zh_CN")};
    };

}

#endif
