# ImageSourceTool GUI 插件：tool.json 内嵌为 Qt 插件元数据；面板为 QML（ImageSourceToolPanel.qml）。
agv_toolbox_add_gui_plugin(agv_toolbox_image_source_gui)
target_link_libraries(agv_toolbox_image_source_gui PRIVATE agile_vision.core Qt6::Quick)

qt_add_resources(agv_toolbox_image_source_gui "image_source_qml"
    PREFIX "/agv_toolbox/image_source"
    FILES ImageSourceToolPanel.qml
)
