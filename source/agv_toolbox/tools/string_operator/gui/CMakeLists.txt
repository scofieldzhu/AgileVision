# StringOperatorTool GUI 插件：tool.json 内嵌为 Qt 插件元数据；面板为 QML（StringOperatorToolPanel.qml）。
agv_toolbox_add_gui_plugin(agv_toolbox_string_operator_gui)
target_link_libraries(agv_toolbox_string_operator_gui PRIVATE agile_vision.core Qt6::Quick)

qt_add_resources(agv_toolbox_string_operator_gui "string_operator_qml"
    PREFIX "/agv_toolbox/string_operator"
    FILES StringOperatorToolPanel.qml
)
