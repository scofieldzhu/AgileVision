# 示例工具插件：产物后缀为 .agvt，供 ToolFactory 按插件 ABI 加载。
# 仅作测试夹具（AGV_BUILD_TESTS），不参与安装与包导出。
file(GLOB sample_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
file(GLOB sample_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h")

add_library(agv_sample_tool SHARED ${sample_sources} ${sample_headers})
target_link_libraries(agv_sample_tool PRIVATE
    agv_build_config
    agile_vision.core
)
target_compile_definitions(agv_sample_tool PRIVATE AGV_SAMPLE_TOOL_EXPORT)
set_target_properties(agv_sample_tool PROPERTIES
    DEBUG_POSTFIX "_d"
    SUFFIX ".agvt"
)

# 反例夹具：同样的工具，但不导出 GetToolLayoutVersion，用于验证宿主拒绝加载旧布局插件。
add_library(agv_sample_tool_legacy SHARED ${sample_sources} ${sample_headers})
target_link_libraries(agv_sample_tool_legacy PRIVATE
    agv_build_config
    agile_vision.core
)
target_compile_definitions(agv_sample_tool_legacy PRIVATE
    AGV_SAMPLE_TOOL_EXPORT
    AGV_SAMPLE_TOOL_LEGACY
)
set_target_properties(agv_sample_tool_legacy PROPERTIES
    DEBUG_POSTFIX "_d"
    SUFFIX ".agvt"
)

# 异常边界夹具：验证宿主对空 clsid、抛异常入口、返回空实例与抛异常删除函数的隔离。
function(agv_add_sample_tool_bad_fixture target_name)
    add_library(${target_name} SHARED ${sample_sources} ${sample_headers})
    target_link_libraries(${target_name} PRIVATE
        agv_build_config
        agile_vision.core
    )
    target_compile_definitions(${target_name} PRIVATE
        AGV_SAMPLE_TOOL_EXPORT
        ${ARGN}
    )
    set_target_properties(${target_name} PROPERTIES
        DEBUG_POSTFIX "_d"
        SUFFIX ".agvt"
    )
endfunction()

agv_add_sample_tool_bad_fixture(agv_sample_tool_empty_clsid AGV_SAMPLE_TOOL_EMPTY_CLSID)
agv_add_sample_tool_bad_fixture(agv_sample_tool_throwing_clsid AGV_SAMPLE_TOOL_THROW_CLSID)
agv_add_sample_tool_bad_fixture(agv_sample_tool_throwing_create AGV_SAMPLE_TOOL_THROW_CREATE)
agv_add_sample_tool_bad_fixture(agv_sample_tool_null_create AGV_SAMPLE_TOOL_NULL_CREATE)
agv_add_sample_tool_bad_fixture(agv_sample_tool_throwing_destroy AGV_SAMPLE_TOOL_THROW_DESTROY)
# 无静态元数据变体：验证 GetToolMeta 可省略，由探针实例反射元数据。
agv_add_sample_tool_bad_fixture(agv_sample_tool_no_static_meta AGV_SAMPLE_TOOL_NO_STATIC_METADATA)
