# MakeTextTool GUI 插件：tool.json 内嵌为 Qt 插件元数据；面板为 QML（MakeTextToolPanel.qml）。
agv_toolbox_add_gui_plugin(agv_toolbox_make_text_gui)
target_link_libraries(agv_toolbox_make_text_gui PRIVATE agile_vision.core Qt6::Quick)

qt_add_resources(agv_toolbox_make_text_gui "make_text_qml"
    PREFIX "/agv_toolbox/make_text"
    FILES MakeTextToolPanel.qml
)
