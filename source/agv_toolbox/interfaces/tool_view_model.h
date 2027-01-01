/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: tool_view_model.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __tool_view_model_h__
#define __tool_view_model_h__

#include "agv_uikit/source_pin_tree.h"
#include <QList>
#include <QObject>
#include <QString>
#include <QVariant>

namespace agv::toolbox {

    /// @brief 属性面板字段的纯 UI 展示快照；不携带任何领域层对象或类型。
    struct ToolPropertyFieldView
    {
        enum class EditorKind
        {
            kInt,
            kFloat,
            kBool,
            kString,
            kStringList
        };

        QString key;
        QString label;
        EditorKind editor = EditorKind::kString;
        QVariant value;
    };

    /// @brief 上游输出引脚的解析结果（纯 Qt 数据）。
    struct ToolSourcePinRef
    {
        QString owner_name;
        QString pin_key;
        QString reference;
        agv::uikit::SourcePinValueType type = agv::uikit::SourcePinValueType::kUnknown;
        /// @brief 引脚当前值；未产生数据时为无效 QVariant。
        QVariant value;
    };

    /// @brief 工具面板视图模型抽象：View（GUI 插件、面板、QML）访问工具状态的唯一入口。
    /// 只暴露纯 Qt 数据类型与面向界面的命令，不出现 agv::core 类型；
    /// 宿主（Studio）用领域适配器（viewmodel/core_tool_view_model.h）提供实现。
    /// 所有权：ToolGuiPlugin::createPanel / ToolQmlPanel::createQuickPanel 被调用即接管所有权，
    /// 实现须把 view_model 挂到返回的视图或控制器对象树下。
    class ToolViewModel : public QObject
    {
    public:
        explicit ToolViewModel(QObject* parent = nullptr)
            : QObject(parent)
        {
        }
        ~ToolViewModel() override = default;

        /// @brief 工具实例标识（日志用）与实例名。
        virtual QString toolIid() const = 0;
        virtual QString toolName() const = 0;
        /// @brief 修改工具实例名（写入 Tool::name；UTF-8 文本，可含中文）。
        /// 空名、同流程重名或工具正在执行时拒绝并保持原名；成功返回 true。
        virtual bool setToolName(const QString& name) = 0;

        /// @brief 读属性值：index >= 0 读取列表属性第 index 项；属性缺失或越界返回无效 QVariant。
        virtual QVariant propertyValue(const QString& key, int index = -1) const = 0;
        /// @brief 写属性值：支持 QString / QStringList / int / double / bool；返回工具是否接受写入。
        virtual bool setPropertyValue(const QString& key, const QVariant& value, int index = -1) = 0;
        /// @brief 调整列表属性长度（保留已有项，新项按默认值初始化）。
        virtual bool resizeProperty(const QString& key, int size) = 0;
        /// @brief 列表属性长度；属性不存在返回 0。
        virtual int propertySize(const QString& key) const = 0;

        /// @brief 反射通用属性面板字段（跳过 ui.* 画布布局键）。
        virtual QList<ToolPropertyFieldView> propertyFields() const = 0;
        /// @brief 通用属性面板按字段 key 写回属性值。
        virtual bool setPropertyField(const QString& key, const QVariant& value) = 0;

        /// @brief 把同流程其他工具的输出引脚投影为纯 UI 数据源树快照（排除自身与 Status 引脚）。
        virtual agv::uikit::SourcePinTreeSnapshot captureSourceTree() const = 0;
        /// @brief 解析 "工具名.引脚名" 引用并按 filter 校验类型；成功时填充 out。
        virtual bool resolveSourcePin(const QString& reference, const agv::uikit::SourcePinTypeFilter& filter,
            ToolSourcePinRef* out) const = 0;
        /// @brief 读本工具输出引脚的当前值；没有数据时返回无效 QVariant。
        virtual QVariant sourcePinValue(const QString& pin_key) const = 0;
        /// @brief 把 "工具名.引脚名" 指向的上游输出连接到本工具 sink 引脚；引用非法或类型不兼容返回 false。
        virtual bool connectSource(const QString& sink_key, const QString& reference) = 0;
        /// @brief 解除 sink 引脚的连接。
        virtual bool disconnectSource(const QString& sink_key) = 0;
        /// @brief sink 引脚是否已绑定上游输出。
        virtual bool isSourceConnected(const QString& sink_key) const = 0;
        /// @brief sink 引脚绑定来源引用 "工具名.引脚名"；未绑定返回空串。
        virtual QString sinkSourceReference(const QString& sink_key) const = 0;
        /// @brief 读 sink 引脚的当前值（已绑定时读上游缓冲）；没有可用值时返回无效 QVariant。
        virtual QVariant sinkPinValue(const QString& sink_key) const = 0;

        /// @brief 执行一次工具逻辑（试运行），返回工具是否报告成功。
        virtual bool run() = 0;
    };

}

#endif
