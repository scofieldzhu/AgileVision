# ---------------------------------------------------------------------------
# AGV Studio：基于 Qt 6.8 / QML 的流程编排工作台（AGV 框架的可视化前端）。
#
# 本目标不是框架模块：它消费 agile_vision.core，产出可执行程序。QML 文件通过
# qt_add_qml_module 编入资源，URI 为 AgvStudio。
# ---------------------------------------------------------------------------
find_package(Qt6 6.8 QUIET COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    Widgets
    QuickWidgets
    LinguistTools
)

if(NOT Qt6_FOUND)
    # 框架本身不依赖 Qt：缺少 Qt 时跳过工作台，而不是让整个工程配置失败。
    message(WARNING "Qt 6.8 not found, AGV Studio is skipped (set AGV_BUILD_STUDIO=OFF to silence).")
    return()
endif()

qt_standard_project_setup()

# QML 统一放在 qml/ 平铺目录：模块内类型互相可见，省去子目录 URI 的解析成本。
# 资源别名去掉 qml/ 前缀：QML 模块 URI 已经是 AgvStudio，URL 保持最短。
file(GLOB studio_qml_files RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml")
foreach(qml_file IN LISTS studio_qml_files)
    get_filename_component(qml_alias "${qml_file}" NAME)
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_alias})
endforeach()
# Theme 与基础控件已上移到 AgvUiKit；本模块只保留业务组件。
# 用户界面编辑的样式令牌单例，供全部界面编辑 QML 组件共享。
set_source_files_properties(qml/UiEditorStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_executable(agv_studio
    main.cpp
    studio_controller.cpp
    studio_controller.h
    studio_document.cpp
    studio_document.h
    agv_tool_plugin_manager.cpp
    agv_tool_plugin_manager.h
    studio_shell.cpp
    studio_shell.h
)

qt_add_qml_module(agv_studio
    URI AgvStudio
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        ${studio_qml_files}
)

# 中文翻译：源码保留英文源文，通过 .ts/.qm 让界面默认显示中文。
# qm 编入可执行文件资源，运行时按 ":/i18n/<name>_zh_CN.qm" 加载。
# 工具箱每个工具插件与共享控件各用独立语言文件（source/agv_toolbox/i18n/*.ts）。
file(GLOB toolbox_i18n_ts_files CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../agv_toolbox/i18n/*.ts"
)
qt_add_translation(studio_qm_files
    "${CMAKE_CURRENT_SOURCE_DIR}/i18n/agv_studio_zh_CN.ts"
    ${toolbox_i18n_ts_files}
)
foreach(qm_file IN LISTS studio_qm_files)
    get_filename_component(qm_alias "${qm_file}" NAME)
    set_source_files_properties("${qm_file}" PROPERTIES QT_RESOURCE_ALIAS "${qm_alias}")
endforeach()
qt_add_resources(agv_studio "studio_i18n"
    PREFIX "/i18n"
    FILES ${studio_qm_files}
)

set_target_properties(agv_studio PROPERTIES
    WIN32_EXECUTABLE ON
    DEBUG_POSTFIX "_d"
)

target_compile_features(agv_studio PRIVATE cxx_std_20)
target_compile_options(agv_studio PRIVATE /utf-8)
if(MSVC)
    # Qt 6.8 头文件在 /W4 下存在 C4702（不可达代码）模板告警，只对本目标抑制该项。
    target_compile_options(agv_studio PRIVATE /wd4702)
endif()
target_include_directories(agv_studio PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/source/agv_toolbox/interfaces"
    "${CMAKE_SOURCE_DIR}/source/agv_toolbox/viewmodel"
)
target_link_libraries(agv_studio PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::QuickDialogs2
    Qt6::Widgets
    Qt6::QuickWidgets
    agv_uikit
    agile_vision.core
    agv_build_config
)

install(TARGETS agv_studio RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

# 安装时把 Qt 运行时与 QML 依赖一并部署，得到可直接分发的目录。
qt_generate_deploy_qml_app_script(
    TARGET agv_studio
    OUTPUT_SCRIPT studio_deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${studio_deploy_script})
