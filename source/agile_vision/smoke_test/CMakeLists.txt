# 引擎/引脚/序列化集成用例（不依赖外部 .agvt 插件）。
add_executable(agv_smoke_test smoke_test.cpp)
target_link_libraries(agv_smoke_test PRIVATE
    agv_build_config
    agile_vision.basic
    agile_vision.core
)
set_target_properties(agv_smoke_test PROPERTIES DEBUG_POSTFIX "_d")
enable_testing()
add_test(NAME agv_smoke_test COMMAND agv_smoke_test)
# 自等/死锁类回归会挂住用例，用超时把它转成失败而不是无限等待。
set_tests_properties(agv_smoke_test PROPERTIES TIMEOUT 120)

if(AGV_BUILD_TOOLBOX)
# 插件端到端用例：独立目标，把示例 .agvt 与 toolbox 逻辑插件的绝对路径注入测试，确保先构建插件。
add_executable(agv_toolbox_test toolbox_test.cpp)
target_link_libraries(agv_toolbox_test PRIVATE
    agv_build_config
    agile_vision.basic
    agile_vision.core
)
set_target_properties(agv_toolbox_test PROPERTIES DEBUG_POSTFIX "_d")
target_compile_definitions(agv_toolbox_test PRIVATE
    AGV_SAMPLE_TOOL_FILE="$<TARGET_FILE:agv_sample_tool>"
    AGV_SAMPLE_TOOL_LEGACY_FILE="$<TARGET_FILE:agv_sample_tool_legacy>"
    AGV_SAMPLE_TOOL_EMPTY_CLSID_FILE="$<TARGET_FILE:agv_sample_tool_empty_clsid>"
    AGV_SAMPLE_TOOL_THROWING_CLSID_FILE="$<TARGET_FILE:agv_sample_tool_throwing_clsid>"
    AGV_SAMPLE_TOOL_THROWING_CREATE_FILE="$<TARGET_FILE:agv_sample_tool_throwing_create>"
    AGV_SAMPLE_TOOL_NULL_CREATE_FILE="$<TARGET_FILE:agv_sample_tool_null_create>"
    AGV_SAMPLE_TOOL_THROWING_DESTROY_FILE="$<TARGET_FILE:agv_sample_tool_throwing_destroy>"
    AGV_SAMPLE_TOOL_NO_STATIC_META_FILE="$<TARGET_FILE:agv_sample_tool_no_static_meta>"
    AGV_TOOLBOX_CONDITION_CHECK_FILE="$<TARGET_FILE:agv_toolbox_condition_check>"
    AGV_TOOLBOX_STRING_BRANCH_FILE="$<TARGET_FILE:agv_toolbox_string_branch>"
    AGV_TOOLBOX_WAIT_EXEC_FILE="$<TARGET_FILE:agv_toolbox_wait_exec>"
    AGV_TOOLBOX_SYNC_EXEC_FILE="$<TARGET_FILE:agv_toolbox_sync_exec>"
    AGV_TOOLBOX_LOOP_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_loop_process>"
    AGV_TOOLBOX_BREAK_LOOP_FILE="$<TARGET_FILE:agv_toolbox_break_loop>"
    AGV_TOOLBOX_CONDITION_BRANCH_FILE="$<TARGET_FILE:agv_toolbox_condition_branch>"
    AGV_TOOLBOX_ASYNC_EXEC_FILE="$<TARGET_FILE:agv_toolbox_async_exec>"
    AGV_TOOLBOX_LOGIC_OPERATOR_FILE="$<TARGET_FILE:agv_toolbox_logic_operator>"
    AGV_TOOLBOX_MAKE_TEXT_FILE="$<TARGET_FILE:agv_toolbox_make_text>"
)
add_dependencies(agv_toolbox_test agv_sample_tool agv_sample_tool_legacy agv_sample_tool_empty_clsid agv_sample_tool_throwing_clsid agv_sample_tool_throwing_create agv_sample_tool_null_create agv_sample_tool_throwing_destroy agv_sample_tool_no_static_meta agv_toolbox_condition_check agv_toolbox_string_branch agv_toolbox_wait_exec agv_toolbox_sync_exec agv_toolbox_loop_process agv_toolbox_break_loop agv_toolbox_condition_branch agv_toolbox_async_exec agv_toolbox_logic_operator agv_toolbox_make_text)
add_test(NAME agv_toolbox_test COMMAND agv_toolbox_test)
set_tests_properties(agv_toolbox_test PROPERTIES TIMEOUT 120)
endif()

# 基础/序列化用例：独立目标，聚焦 graphics/basic/core 的数据与协议往返。
add_executable(agv_basic_test basic_test.cpp)
target_link_libraries(agv_basic_test PRIVATE
    agv_build_config
    agile_vision.basic
    agile_vision.core
)
set_target_properties(agv_basic_test PROPERTIES DEBUG_POSTFIX "_d")
add_test(NAME agv_basic_test COMMAND agv_basic_test)
set_tests_properties(agv_basic_test PROPERTIES TIMEOUT 60)
