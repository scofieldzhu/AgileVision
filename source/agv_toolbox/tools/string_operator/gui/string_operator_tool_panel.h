/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_tool_panel.h
 *   Copyright (c) 2026 scofieldzhu
 *  
 *   MIT License
 */

#ifndef __agv_toolbox_string_operator_tool_panel_h__
#define __agv_toolbox_string_operator_tool_panel_h__

#include "tool_property_panel.h"

namespace agv::toolbox::string_operator {

    /// @brief QWidget 兜底面板：宿主不支持 QML 面板时按 Tool::propertyMetadata() 自动生成属性编辑器。
    class StringOperatorToolPanel final : public ToolPropertyPanel
    {
        Q_OBJECT
    public:
        explicit StringOperatorToolPanel(QWidget* parent = nullptr);
    };

}

#endif
