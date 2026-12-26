/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_tool_panel.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_logic_operator_tool_panel_h__
#define __agv_toolbox_logic_operator_tool_panel_h__

#include "tool_property_panel.h"

namespace agv::toolbox::logic_operator {

    /// @brief QWidget 兜底面板：宿主不支持 QML 面板时按 Tool::propertyMetadata() 自动生成属性编辑器。
    class LogicOperatorToolPanel final : public ToolPropertyPanel
    {
        Q_OBJECT
    public:
        explicit LogicOperatorToolPanel(QWidget* parent = nullptr);
    };

}

#endif
