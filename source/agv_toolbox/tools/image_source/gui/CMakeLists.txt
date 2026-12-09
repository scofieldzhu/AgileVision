# ImageSourceTool GUI 插件：tool.json 内嵌为 Qt 插件元数据；面板直接读写逻辑工具属性。
agv_toolbox_add_gui_plugin(agv_toolbox_image_source_gui)
target_link_libraries(agv_toolbox_image_source_gui PRIVATE agile_vision.core)
