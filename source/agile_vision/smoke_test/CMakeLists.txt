# 自包含冒烟测试：非交互，覆盖序列化往返与反序列化边界。
add_executable(agv_smoke_test smoke_test.cpp)
target_link_libraries(agv_smoke_test PRIVATE
    agv_build_config
    agile_vision.basic
    agile_vision.core
)
set_target_properties(agv_smoke_test PROPERTIES DEBUG_POSTFIX "_d")

# 插件端到端用例：把示例 .agvt 的绝对路径注入测试，确保先构建插件再跑测试。
target_compile_definitions(agv_smoke_test PRIVATE
    AGV_SAMPLE_TOOL_FILE="$<TARGET_FILE:agv_sample_tool>"
    AGV_SAMPLE_TOOL_LEGACY_FILE="$<TARGET_FILE:agv_sample_tool_legacy>"
    AGV_TOOLBOX_CONDITION_FILE="$<TARGET_FILE:agv_toolbox_condition_process>"
    AGV_TOOLBOX_STRING_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_string_process>"
    AGV_TOOLBOX_WAIT_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_wait_process>"
    AGV_TOOLBOX_SYNC_PROCEDURE_FILE="$<TARGET_FILE:agv_toolbox_sync_procedure>"
    AGV_TOOLBOX_LOOP_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_loop_process>"
    AGV_TOOLBOX_BREAK_FILE="$<TARGET_FILE:agv_toolbox_break_tool>"
    AGV_TOOLBOX_BRANCH_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_branch_process>"
    AGV_TOOLBOX_ASYNC_PROCESS_FILE="$<TARGET_FILE:agv_toolbox_async_process>"
)
add_dependencies(agv_smoke_test agv_sample_tool agv_sample_tool_legacy agv_toolbox_condition_process agv_toolbox_string_process agv_toolbox_wait_process agv_toolbox_sync_procedure agv_toolbox_loop_process agv_toolbox_break_tool agv_toolbox_branch_process agv_toolbox_async_process)

enable_testing()
add_test(NAME agv_smoke_test COMMAND agv_smoke_test)
# 自等/死锁类回归会挂住用例，用超时把它转成失败而不是无限等待。
set_tests_properties(agv_smoke_test PROPERTIES TIMEOUT 120)
