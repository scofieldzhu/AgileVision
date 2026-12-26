# LogicOperatorTool GUI 插件：tool.json 内嵌为 Qt 插件元数据；面板为 QML（LogicOperatorToolPanel.qml）。
agv_toolbox_add_gui_plugin(agv_toolbox_logic_operator_gui)
target_link_libraries(agv_toolbox_logic_operator_gui PRIVATE agile_vision.core Qt6::Quick)

qt_add_resources(agv_toolbox_logic_operator_gui "logic_operator_qml"
    PREFIX "/agv_toolbox/logic_operator"
    FILES LogicOperatorToolPanel.qml
)
