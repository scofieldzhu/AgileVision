# ---------------------------------------------------------------------------
# agv_toolbox：工具插件工程。
#
# 每个研发工具 = 两个子工程：
#   - logic/：逻辑实现插件（.agvt，复用 ToolFactory 的 C ABI，框架保持不依赖 Qt）；
#   - gui/  ：界面实现插件（Qt QPluginLoader），依赖 logic/ 的 *_contract.h 契约头。
#
# 详见 README.md。多数逻辑插件 Qt-free；图像源工具因 QImage 解码依赖 Qt6::Gui。
# ---------------------------------------------------------------------------
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/agv_toolbox_logic_plugin.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/agv_toolbox_gui_plugin.cmake")

# 共享 GUI 接口（纯头文件 INTERFACE 目标），供所有 GUI 插件引用。
# interfaces/：GUI 插件边界与纯 UI 视图（不依赖 core）；
# viewmodel/：面板 ViewModel 层的领域适配器（允许包含 agile_vision/core）。
add_library(agv_toolbox_interfaces INTERFACE)
target_include_directories(agv_toolbox_interfaces INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/interfaces"
    "${CMAKE_CURRENT_SOURCE_DIR}/viewmodel"
)

find_package(Qt6 6.8 QUIET COMPONENTS Widgets Quick QuickControls2 QuickLayouts)

# 逻辑插件（Qt-free，无条件构建）
add_subdirectory(tools/string_branch/logic)
add_subdirectory(tools/wait_exec/logic)
add_subdirectory(tools/sync_exec/logic)
add_subdirectory(tools/loop_process/logic)
add_subdirectory(tools/break_loop/logic)
add_subdirectory(tools/condition_check/logic)
add_subdirectory(tools/condition_branch/logic)
add_subdirectory(tools/async_exec/logic)
add_subdirectory(tools/string_operator/logic)
add_subdirectory(tools/logic_operator/logic)
add_subdirectory(tools/make_text/logic)

if(Qt6_FOUND)
    qt_standard_project_setup()
    target_link_libraries(agv_toolbox_interfaces INTERFACE Qt6::Core)
    # 共享控件来自 source/agv_uikit（AgvUiKit）；GUI 面板统一 import AgvUiKit 1.0。
    # 图像源逻辑插件依赖 Qt6::Gui（QImage 解码）
    add_subdirectory(tools/image_source/logic)
endif()

# GUI 插件（依赖 Qt6::Widgets）
if(Qt6_FOUND)
    add_subdirectory(tools/string_branch/gui)
    add_subdirectory(tools/wait_exec/gui)
    add_subdirectory(tools/sync_exec/gui)
    add_subdirectory(tools/loop_process/gui)
    add_subdirectory(tools/break_loop/gui)
    add_subdirectory(tools/condition_check/gui)
    add_subdirectory(tools/condition_branch/gui)
    add_subdirectory(tools/async_exec/gui)
    add_subdirectory(tools/string_operator/gui)
    add_subdirectory(tools/logic_operator/gui)
    add_subdirectory(tools/make_text/gui)
    add_subdirectory(tools/image_source/gui)
else()
    message(WARNING "Qt 6.8 Widgets not found, agv_toolbox GUI plugins are skipped.")
endif()
