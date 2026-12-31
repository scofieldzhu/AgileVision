# ---------------------------------------------------------------------------
# GUI 插件通用模板：把每个工具的 gui/ 子目录编译为 Qt 插件（QPluginLoader）。
#
# 约定：
#   - 目录内 *.cpp / *.h 由 GLOB 自动收集；
#   - 依赖逻辑子工程 ../logic 下的 *_contract.h 契约头（只 include，不链接逻辑 DLL）；
#   - GUI 插件属 View 层：只接收宿主注入的 ToolViewModel，不包含/链接 agile_vision.core；
#   - 产物为 Qt MODULE 插件（无导入库），Debug 加 _d，QPluginLoader 按路径加载。
# ---------------------------------------------------------------------------
function(agv_toolbox_add_gui_plugin target)
    file(GLOB gui_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
    file(GLOB gui_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

    qt_add_plugin(${target} ${gui_sources} ${gui_headers} "${CMAKE_CURRENT_SOURCE_DIR}/../../../interfaces/tool_property_panel.h")
    target_link_libraries(${target} PRIVATE
        Qt6::Widgets
        agv_toolbox_interfaces
        agv_uikit
    )
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../logic"
    )
    set_target_properties(${target} PROPERTIES
        AUTOMOC ON
        AUTOUIC ON
        AUTORCC ON
        DEBUG_POSTFIX "_d"
    )
endfunction()
