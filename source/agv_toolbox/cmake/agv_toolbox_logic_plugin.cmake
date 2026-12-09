# ---------------------------------------------------------------------------
# 逻辑插件通用模板：把每个工具的 logic/ 子目录编译为 .agvt 插件（Qt-free）。
#
# 约定：
#   - 目录内 *.cpp / *.h 由 GLOB 自动收集；
#   - export_define 是导出宏开关（如 AGV_STRING_PROCESS_TOOL_EXPORT），与目录内 *_export.h 一致；
#   - 产物后缀 .agvt、Debug 加 _d，供宿主 ToolFactory::loadToolFile 加载。
# ---------------------------------------------------------------------------
function(agv_toolbox_add_logic_plugin target export_define)
    file(GLOB logic_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
    file(GLOB logic_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

    add_library(${target} SHARED ${logic_sources} ${logic_headers})
    target_link_libraries(${target} PRIVATE
        agv_build_config
        agile_vision.core
    )
    target_compile_definitions(${target} PRIVATE ${export_define})
    set_target_properties(${target} PROPERTIES
        DEBUG_POSTFIX "_d"
        SUFFIX ".agvt"
    )
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()
