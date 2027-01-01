# ---------------------------------------------------------------------------
# AgvUiKit：AGV 设计系统的共享 QML 控件模块。
#
# 这是 Instrument UI v2 的唯一事实源：AgvStudio 主界面与所有 AgvToolbox
# 工具面板都 import AgvUiKit 1.0，共用同一份 Theme 单例与基础控件。
# 修改这里的令牌或控件，两个消费方同时生效。
# ---------------------------------------------------------------------------
find_package(Qt6 6.8 QUIET COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    QuickLayouts
)

if(NOT Qt6_FOUND)
    message(WARNING "Qt 6.8 not found, AgvUiKit is skipped.")
    return()
endif()

qt_standard_project_setup()

# 资源别名去掉 qml/ 前缀：模块内互相引用时类型名保持最短。
file(GLOB uikit_qml_names RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/qml" CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml")
set(uikit_qml_files)
foreach(qml_name IN LISTS uikit_qml_names)
    list(APPEND uikit_qml_files "qml/${qml_name}")
    set_source_files_properties("qml/${qml_name}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(agv_uikit
    URI AgvUiKit
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/AgvUiKit"
    QML_FILES ${uikit_qml_files}
)

target_link_libraries(agv_uikit PUBLIC
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
)
if(MSVC)
    # Qt 6.8 头文件在 /W4 下存在 C4702（不可达代码）模板告警，只对本目标抑制该项。
    target_compile_options(agv_uikit PRIVATE /wd4702)
endif()

# 纯 UI 展示层 C++ 头文件（例如 source_pin_tree.h）：只允许依赖 Qt，禁止包含 agile_vision/core。
target_include_directories(agv_uikit INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
