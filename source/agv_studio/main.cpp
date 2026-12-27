/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: main.cpp  
 *   Copyright (c) 2024-2024 scofieldzhu
 *  
 *   MIT License
 */

#include <QApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWidget>
#include <QQmlContext>
#include <QQuickStyle>
#include "studio_controller.h"
#include "studio_document.h"
#include "studio_shell.h"
#include "agile_vision/core/tool.h"
#include <QQuickWindow>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QImage>
#include <QDir>
#include <QStandardPaths>
#include <QLibrary>
#include <QLoggingCategory>
#include <QTranslator>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
    void StudioMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
    {
        const char* level = "info";
        switch(type){
            case QtDebugMsg:
                level = "debug";
                break;
            case QtInfoMsg:
                level = "info";
                break;
            case QtWarningMsg:
                level = "warn";
                break;
            case QtCriticalMsg:
                level = "critical";
                break;
            case QtFatalMsg:
                level = "fatal";
                break;
        }
        const QByteArray text = msg.toUtf8();
        std::fprintf(stderr, "[%s] %s\n", level, text.constData());
        std::fflush(stderr);
        Q_UNUSED(context);
    }

    struct CommandLine
    {
        QString screenshot_path;
        int screenshot_delay_ms = 1400;
        bool self_test = false;
        bool toolbox_self_test = false;
        QStringList add_tools;
        bool autoplay = false;
        bool light_theme = false;
        int flow_index = -1;
        QString full_panel;
        bool collapse_verdict = false;
        double canvas_zoom = 0.0;
        bool pan_mode = false;
        bool fullscreen_exit = false;
        bool flow_menu = false;
        bool scheme_view = false;
        QList<QPoint> ui_clicks;
        QPoint ui_drag_from{-1, -1};
        QPoint ui_drag_to{-1, -1};
        bool hold_click = false;
        int param_tab = -1;
        QString ui_key;
    };

    /// @brief 无界面自检：跑一帧真实 Process，再做拓扑序列化往返。
    int RunSelfTest()
    {
        using agv::studio::FrameResult;
        using agv::studio::StudioDocument;

        StudioDocument document;
        const bool startup_blank = document.flowCount() == 1 && document.tools().empty();
        // 自检显式构建演示工程（启动默认工程为空流程）。
        document.buildDemoProject();
        const bool frame_ok = document.runFrame();
        const FrameResult frame = document.lastFrame();
        const int tool_count = static_cast<int>(document.tools().size());
        const int flow_count = document.flowCount();
        const std::string flow_two_name = document.flowName(1);
        const int flow_two_nodes = document.flowNodeCount(1);
        agv::studio::SchemeMeta scheme = document.schemeMeta();
        scheme.name = "Self-check Scheme";
        document.setSchemeMeta(scheme);
        agv::studio::FlowMeta flow_meta = document.flowMeta(1);
        flow_meta.retry = 4;
        document.setFlowMeta(1, flow_meta);
        const int total_tools = document.totalToolCount();
        const int first_edges = document.flowEdgeCount(0);
        const QByteArray data = document.serialize();

        StudioDocument restored;
        const bool loaded = restored.load(data);
        int restored_edges = 0;
        for(auto* tool : restored.tools()){
            restored_edges += static_cast<int>(tool->collectSinkLinkages().size());
        }
        const auto* locate = restored.findTool("n2");
        const int locate_x = locate != nullptr ? locate->propertyInt("ui.x").value_or(-1) : -1;
        const std::string locate_name = locate != nullptr ? locate->nameCopy() : std::string();

        // 引脚级连接：输出可扇出到新的输入，断开后边数复原。
        const int edge_count_before_pin_test = restored.flowEdgeCount(0);
        const bool pin_connected = restored.connectPins("n3", "out", "n6", "data");
        const bool pin_connect_ok = pin_connected && restored.flowEdgeCount(0) == edge_count_before_pin_test + 1;
        restored.disconnectPins("n6", "data");
        const bool pin_disconnect_ok = restored.flowEdgeCount(0) == edge_count_before_pin_test;

        // 多流程：新增 / 删除一个流程，切回索引 0 后确认节点仍可访问；新建流程保持空。
        const int before_flow_count = restored.flowCount();
        const int created_index = restored.createFlow("Self-check Process");
        const bool flow_index_ok = created_index == before_flow_count && restored.flowCount() == before_flow_count + 1;
        const bool flow_created = flow_index_ok && restored.flowNodeCount(created_index) == 0;
        const bool flow_deleted = restored.deleteFlow(created_index) && restored.flowCount() == before_flow_count;
        restored.setCurrentFlow(0);

        // 启动空流程的保存/打开往返：不应凭空生成工具节点。
        StudioDocument blank;
        const QByteArray blank_data = blank.serialize();
        StudioDocument blank_restored;
        const bool blank_roundtrip = startup_blank && blank.flowCount() == 1 && blank.tools().empty()
            && blank_restored.load(blank_data) && blank_restored.flowCount() == 1 && blank_restored.tools().empty();

        const bool frame_pass = frame_ok && frame.valid && frame.frame == 1285 && tool_count == 6;
        const bool data_pass = !data.isEmpty() && loaded && restored.tools().size() == 6;
        const bool edge_pass = restored_edges == 7 && locate_x == 190 && locate_name == "LOCATE_01";
        const bool flow_names_ok = flow_two_name == "Appearance Inspection · v1.0" && restored.flowName(1) == "Appearance Inspection · v1.0";
        const bool flow_counts_ok = flow_count == 3 && flow_two_nodes == 4 && restored.flowCount() == 3 && restored.flowNodeCount(0) == 6;
        const bool meta_name_ok = restored.schemeMeta().name == "Self-check Scheme";
        const bool meta_flow_stats_ok = total_tools == 14 && first_edges == 7;
        const bool meta_stats_ok = restored.flowMeta(1).retry == 4 && meta_flow_stats_ok && restored.flowEdgeCount(1) == 4;
        const bool meta_ok = meta_name_ok && meta_stats_ok;
        const bool flows_pass = flow_names_ok && flow_counts_ok && meta_ok;
        const bool document_pass = frame_pass && data_pass && edge_pass && flows_pass && flow_created && flow_deleted;
        const bool pass = document_pass && pin_connect_ok && pin_disconnect_ok && blank_roundtrip;
        std::fprintf(stderr, "[selftest] frame=%d ok=%d tools=%d flows=%d(%s:%d) bytes=%d loaded=%d edges=%d name=%s x=%d flow_crud=%d blank=%d -> %s\n",
            frame.frame, frame.ok ? 1 : 0, tool_count, flow_count, flow_two_name.c_str(), flow_two_nodes,
            static_cast<int>(data.size()), loaded ? 1 : 0, restored_edges, locate_name.c_str(), locate_x,
            (flow_created && flow_deleted) ? 1 : 0, blank_roundtrip ? 1 : 0, pass ? "PASS" : "FAIL");
        return pass ? 0 : 1;
    }

    int RunToolboxSelfTest()
    {
        using agv::studio::StudioDocument;

        const QString plugin_dir = QCoreApplication::applicationDirPath();
        StudioDocument document;
        document.loadToolboxPlugins(plugin_dir);
        const auto* info = document.findPluginByType("image_source");
        const bool found = info != nullptr && info->clsid == "image-source-tool";
        const bool en_meta_ok = found && info->display_name == "Image Source Tool"
            && info->category == "Image Acquisition"
            && info->description == "Read images from a local folder as a sequence.";
        const std::string en_image_description = found ? info->description : std::string();
        const std::string zh_image = "\xE5\x9B\xBE\xE5\x83\x8F\xE6\xBA\x90";
        const std::string zh_image_category = "\xE5\x9B\xBE\xE5\x83\x8F\xE9\x87\x87\xE9\x9B\x86";
        const std::string zh_branch_name = "\xE6\x9D\xA1\xE4\xBB\xB6\xE5\x88\x86\xE6\x94\xAF";
        const std::string zh_check_name = "\xE6\x9D\xA1\xE4\xBB\xB6\xE6\xA3\x80\xE6\xB5\x8B";
        document.setLanguage("zh_CN");
        const auto* zh_info = document.findPluginByType("image_source");
        const bool zh_meta_ok = zh_info != nullptr && zh_info->display_name == zh_image
            && zh_info->category == zh_image_category && !zh_info->description.empty()
            && zh_info->description != en_image_description;
        const auto* branch_info = document.findPluginByType("condition_branch");
        const auto* check_info = document.findPluginByType("condition_check");
        const bool renamed_ok = branch_info != nullptr && branch_info->clsid == "condition-branch-tool"
            && branch_info->display_name == zh_branch_name && check_info != nullptr
            && check_info->clsid == "condition-check-tool" && check_info->display_name == zh_check_name;
        bool variant_ok = false;
        for(const QVariant& entry : document.pluginToolsVariant()){
            const QVariantMap map = entry.toMap();
            if(map.value("type") == "image_source"){
                variant_ok = map.value("name") == QString::fromStdString(zh_image)
                    && map.value("group") == QString::fromStdString(zh_image_category)
                    && !map.value("description").toString().isEmpty()
                    && map.value("description").toString() != "Read images from a local folder as a sequence.";
            }
        }
        document.setLanguage("en");
        const auto* restored_info = document.findPluginByType("image_source");
        const bool locale_restore_ok = restored_info != nullptr && restored_info->display_name == "Image Source Tool"
            && restored_info->category == "Image Acquisition";
        document.setLanguage("fr_FR");
        const auto* fallback_info = document.findPluginByType("image_source");
        const bool locale_fallback_ok = fallback_info != nullptr && fallback_info->display_name == "Image Source Tool";
        document.setLanguage("zh_CN");
        const bool metadata_ok = en_meta_ok && zh_meta_ok && renamed_ok && variant_ok && locale_restore_ok && locale_fallback_ok;
        std::fprintf(stderr, "[toolbox-selftest] plugin_dir=%s found=%d en=%d zh=%d renamed=%d variant=%d restore=%d fallback=%d\n",
            plugin_dir.toUtf8().constData(), found ? 1 : 0, en_meta_ok ? 1 : 0, zh_meta_ok ? 1 : 0, renamed_ok ? 1 : 0,
            variant_ok ? 1 : 0, locale_restore_ok ? 1 : 0, locale_fallback_ok ? 1 : 0);
        if(!found || !metadata_ok){
            return 1;
        }

        const QString temp_dir = QDir::tempPath() + QStringLiteral("/agv_toolbox_selftest");
        QDir().mkpath(temp_dir);
        QImage test_image(8, 8, QImage::Format_RGB888);
        test_image.fill(Qt::red);
        if(!test_image.save(temp_dir + QStringLiteral("/img_0.png"))){
            std::fprintf(stderr, "[toolbox-selftest] failed to save test image\n");
            return 1;
        }

        agv::core::Tool* tool = document.addPluginTool("image-source-tool", "IMAGE_SOURCE", "", 120, 140);
        if(tool == nullptr){
            std::fprintf(stderr, "[toolbox-selftest] failed to create image source tool\n");
            return 1;
        }
        tool->setPropertyString("Folder", temp_dir.toStdString());
        tool->setPropertyString("Format", "*.png");
        const bool run_ok = tool->run();
        const agv::core::Tool& tool_ref = *tool;
        const auto* total_pin = tool_ref.getSourcePin("TotalCount");
        const auto* index_pin = tool_ref.getSourcePin("CurrentIndex");
        const auto* name_pin = tool_ref.getSourcePin("CurrentFileName");
        const auto* image_pin = tool_ref.getSourcePin("Image");
        const int total = total_pin != nullptr ? total_pin->dataBuffer().getIntValue().value_or(-1) : -1;
        const int index = index_pin != nullptr ? index_pin->dataBuffer().getIntValue().value_or(-1) : -1;
        std::optional<std::string> file_name;
        if(name_pin != nullptr){
            file_name = name_pin->dataBuffer().getStringValueCopy();
        }
        const auto image = image_pin != nullptr ? image_pin->dataBuffer().getImageHandle() : std::nullopt;
        const bool image_ok = image.has_value() && image->image().planes[0].data != nullptr
            && image->image().width == 8 && image->image().height == 8;
        const bool pass = run_ok && total == 1 && index == 0 && file_name.has_value() && *file_name == "img_0.png" && image_ok;
        std::fprintf(stderr, "[toolbox-selftest] run=%d total=%d index=%d file=%s image_ok=%d -> %s\n",
            run_ok ? 1 : 0, total, index, file_name.has_value() ? file_name->c_str() : "(null)", image_ok ? 1 : 0,
            pass ? "PASS" : "FAIL");
        QDir(temp_dir).removeRecursively();
        return pass ? 0 : 1;
    }

    CommandLine ParseCommandLine(const QStringList& args)
    {
        CommandLine options;
        for(int i = 0; i < args.size(); ++i){
            const QString& arg = args.at(i);
            if(arg == "--shot" && i + 1 < args.size()){
                options.screenshot_path = args.at(i + 1);
            }else if(arg.startsWith("--shot=")){
                options.screenshot_path = arg.mid(7);
            }else if(arg == "--shot-delay" && i + 1 < args.size()){
                options.screenshot_delay_ms = args.at(i + 1).toInt();
            }else if(arg == "--selftest"){
                options.self_test = true;
            }else if(arg == "--toolbox-selftest"){
                options.toolbox_self_test = true;
            }else if(arg == "--add-tool" && i + 1 < args.size()){
                options.add_tools.append(args.at(i + 1));
            }else if(arg == "--autoplay"){
                options.autoplay = true;
            }else if(arg == "--light"){
                options.light_theme = true;
            }else if(arg == "--flow" && i + 1 < args.size()){
                options.flow_index = args.at(i + 1).toInt();
            }else if(arg == "--full-panel" && i + 1 < args.size()){
                options.full_panel = args.at(i + 1);
            }else if(arg == "--collapse-verdict"){
                options.collapse_verdict = true;
            }else if(arg == "--canvas-zoom" && i + 1 < args.size()){
                options.canvas_zoom = args.at(i + 1).toDouble();
            }else if(arg == "--pan"){
                options.pan_mode = true;
            }else if(arg == "--fullscreen-exit"){
                options.fullscreen_exit = true;
            }else if(arg == "--flow-menu"){
                options.flow_menu = true;
            }else if(arg == "--scheme"){
                options.scheme_view = true;
            }else if(arg == "--param-tab" && i + 1 < args.size()){
                options.param_tab = args.at(i + 1).toInt();
            }else if(arg == "--key" && i + 1 < args.size()){
                options.ui_key = args.at(i + 1);
            }else if(arg == "--hold"){
                options.hold_click = true;
            }else if(arg == "--drag" && i + 1 < args.size()){
                const QStringList parts = args.at(i + 1).split(',');
                if(parts.size() == 4){
                    options.ui_drag_from = QPoint(parts.at(0).toInt(), parts.at(1).toInt());
                    options.ui_drag_to = QPoint(parts.at(2).toInt(), parts.at(3).toInt());
                }
            }else if(arg == "--click" && i + 1 < args.size()){
                const QStringList parts = args.at(i + 1).split(',');
                if(parts.size() == 2){
                    options.ui_clicks.append(QPoint(parts.at(0).toInt(), parts.at(1).toInt()));
                }
            }
        }
        return options;
    }
}

int main(int argc, char* argv[])
{
    if(argc > 1){
        // 截图模式不放大，保证与设计稿同尺寸对比。
        for(int i = 1; i < argc; ++i){
            if(std::string(argv[i]) == "--shot" || std::string(argv[i]).rfind("--shot=", 0) == 0){
                qputenv("QT_SCALE_FACTOR", "1");
                break;
            }
        }
    }
    QApplication app(argc, argv);

    // 默认加载中文翻译：源码保留英文源文（tr()/qsTr()），界面显示中文。
    QTranslator translator;
    const bool zh_loaded = translator.load(QStringLiteral(":/i18n/agv_studio_zh_CN.qm"));
    if(zh_loaded){
        QCoreApplication::installTranslator(&translator);
    }
    std::fprintf(stderr, "[i18n] zh_CN loaded=%d\n", zh_loaded ? 1 : 0);

    // 工具箱各工具插件与共享控件的独立中文翻译（:/i18n/<name>_zh_CN.qm），与 Studio 语言保持一致。
    std::vector<std::unique_ptr<QTranslator>> toolbox_translators;
    const QStringList qm_name_filter = {QStringLiteral("*_zh_CN.qm")};
    const QStringList toolbox_qm_files = QDir(QStringLiteral(":/i18n")).entryList(qm_name_filter, QDir::Files, QDir::Name);
    for(const QString& qm_file : toolbox_qm_files){
        if(qm_file == QStringLiteral("agv_studio_zh_CN.qm")){
            continue;
        }
        auto tool_translator = std::make_unique<QTranslator>();
        const bool toolbox_loaded = tool_translator->load(QStringLiteral(":/i18n/") + qm_file);
        if(toolbox_loaded){
            QCoreApplication::installTranslator(tool_translator.get());
            toolbox_translators.push_back(std::move(tool_translator));
        }
        std::fprintf(stderr, "[i18n] %s loaded=%d\n", qm_file.toUtf8().constData(), toolbox_loaded ? 1 : 0);
    }

    QGuiApplication::setApplicationName("AGV Studio");
    QGuiApplication::setOrganizationName("AgileVision");
    qInstallMessageHandler(StudioMessageHandler);

    const CommandLine options = ParseCommandLine(app.arguments());
    if(options.self_test){
        return RunSelfTest();
    }
    if(options.toolbox_self_test){
        return RunToolboxSelfTest();
    }

    // 控制器先于引擎构造：引擎析构会触发 QML 对象销毁，此时文档仍需有效。
    agv::studio::StudioController controller;

    // AgvUiKit 是共享 QML 模块（DLL）：宿主没有引用其 C++ 符号时链接器不会让 exe 依赖该 DLL，
    // 这里显式加载，注册 DLL 资源里的 AgvUiKit 模块，避免 "module AgvUiKit is not installed"。
    QLibrary uikit_library(QStringLiteral("agv_uikit"));
    uikit_library.setLoadHints(QLibrary::PreventUnloadHint);
    if(!uikit_library.load()){
        std::fprintf(stderr, "[warn] agv_uikit load failed: %s\n", qPrintable(uikit_library.errorString()));
    }

    QQuickStyle::setStyle("Basic");
    agv::studio::StudioShell shell(&controller);
    auto* context = shell.quickWidget()->rootContext();
    context->setContextProperty("studio", &controller);
    context->setContextProperty("startLight", options.light_theme);
    context->setContextProperty("startFullPanel", options.full_panel);
    context->setContextProperty("startVerdictCollapsed", options.collapse_verdict);
    context->setContextProperty("startCanvasZoom", options.canvas_zoom);
    context->setContextProperty("startPanMode", options.pan_mode);
    context->setContextProperty("startFullExit", options.fullscreen_exit);
    context->setContextProperty("startFlowMenu", options.flow_menu);
    shell.loadMain();
    if(shell.quickWidget()->status() == QQuickWidget::Error){
        return -1;
    }
    controller.setLanguage(zh_loaded ? QStringLiteral("zh_CN") : QStringLiteral("en"));
    shell.resize(1520, 900);
    shell.show();

    // 允许重复传入 --add-tool：依次添加并错开节点坐标，便于验证多工具联动与数据源选择。
    for(int i = 0; i < options.add_tools.size(); ++i){
        controller.addTool(options.add_tools.at(i), QString(), QString(), 80 + i * 190, 140);
    }

    if(options.scheme_view){
        controller.switchFlow(-1);
    }
    if(options.flow_index >= 0){
        controller.switchFlow(options.flow_index);
    }
    if(options.param_tab >= 0){
        controller.setParamTab(options.param_tab);
    }
    // 允许重复传入 --click：按顺序间隔发送，便于验证弹层打开后的二次点击。
    if(!options.ui_clicks.isEmpty()){
        auto* window = shell.quickWidget()->quickWindow();
        if(window != nullptr){
            const bool hold = options.hold_click;
            for(int i = 0; i < options.ui_clicks.size(); ++i){
                const QPoint point = options.ui_clicks.at(i);
                QTimer::singleShot(1200 + i * 450, &app, [window, point, hold](){
                    QMouseEvent press(QEvent::MouseButtonPress, QPointF(point), QPointF(point), QPointF(point),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &press);
                    if(hold){
                        return;
                    }
                    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(point), QPointF(point), QPointF(point),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &release);
                });
            }
        }
    }
    if(options.ui_drag_from.x() >= 0){
        auto* window = shell.quickWidget()->quickWindow();
        if(window != nullptr){
            const QPoint from = options.ui_drag_from;
            const QPoint to = options.ui_drag_to;
            QTimer::singleShot(1400, &app, [window, from, to](){
                QMouseEvent press(QEvent::MouseButtonPress, QPointF(from), QPointF(from), QPointF(from),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &press);
                for(int i = 1; i <= 14; ++i){
                    const QPointF point(from.x() + (to.x() - from.x()) * i / 14.0,
                        from.y() + (to.y() - from.y()) * i / 14.0);
                    QMouseEvent move(QEvent::MouseMove, point, point, point,
                        Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &move);
                }
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(to), QPointF(to), QPointF(to),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &release);
            });
        }
    }
    if(!options.ui_key.isEmpty()){
        auto* window = shell.quickWidget()->quickWindow();
        if(window != nullptr){
            const QString key_name = options.ui_key;
            QTimer::singleShot(1900, &app, [window, key_name](){
                const int key = key_name == "Backspace" ? Qt::Key_Backspace : Qt::Key_Delete;
                QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &press);
                QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &release);
            });
        }
    }
    if(options.autoplay){
        QTimer::singleShot(350, &app, [&controller](){ controller.toggleLoop(); });
    }

    if(!options.screenshot_path.isEmpty()){
        QTimer::singleShot(options.screenshot_delay_ms, &app, [&app, &shell, options](){
            const QImage frame = shell.grab().toImage();
            QDir().mkpath(QFileInfo(options.screenshot_path).absolutePath());
            if(frame.save(options.screenshot_path)){
                std::fprintf(stderr, "[shot] %s %dx%d\n", options.screenshot_path.toUtf8().constData(), frame.width(), frame.height());
            }
            app.quit();
        });
    }
    return app.exec();
}
