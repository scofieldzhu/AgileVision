# 图像源逻辑插件：产物 agv_toolbox_image_source[_d].agvt；图像解码依赖 Qt6::Gui（唯一 Qt 依赖的逻辑插件）。
agv_toolbox_add_logic_plugin(agv_toolbox_image_source AGV_IMAGE_SOURCE_TOOL_EXPORT)
target_link_libraries(agv_toolbox_image_source PRIVATE Qt6::Gui)
