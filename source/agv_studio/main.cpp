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
#include <QQmlEngine>
#include <QQuickStyle>
#include "studio_controller.h"
#include "studio_document.h"
#include "studio_shell.h"
#include "core_tool_view_model.h"
#include "agile_vision/core/tool.h"
#include <QQuickWindow>
#include <QWidget>
#include <QKeyEvent>
#include <QLineEdit>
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
        bool ui_editor = false;
        QList<QPoint> ui_clicks;
        QPoint ui_drag_from{-1, -1};
        QPoint ui_drag_to{-1, -1};
        bool hold_click = false;
        int param_tab = -1;
        QString ui_key;
        /// @brief 启动界面语言：zh_CN（默认中文）/ en（英文源文）。
        QString language{QStringLiteral("zh_CN")};
    };

    /// @brief 无界面自检：加载插件工具、连接并执行一帧真实 Process，再做拓扑序列化往返与流程 CRUD。
    int RunSelfTest()
    {
        using agv::studio::StudioDocument;

        const QString plugin_dir = QCoreApplication::applicationDirPath();
        const QString temp_dir = QDir::tempPath() + QStringLiteral("/agv_studio_selftest");
        QDir().mkpath(temp_dir);
        QImage test_image(8, 8, QImage::Format_RGB888);
        test_image.fill(Qt::blue);
        const bool image_saved = test_image.save(temp_dir + QStringLiteral("/frame_0.png"));

        StudioDocument document;
        document.loadToolboxPlugins(plugin_dir);
        const bool startup_blank = document.flowCount() == 1 && document.tools().empty();

        agv::core::Tool* source = document.addPluginTool("image-source-tool", "IMAGE_SOURCE", "Capture Source", 120, 140);
        agv::core::Tool* check = document.addPluginTool("condition-check-tool", "CONDITION_CHECK", "Verdict Check", 360, 140);
        const int tool_count = static_cast<int>(document.tools().size());
        const bool tools_added = image_saved && source != nullptr && check != nullptr && tool_count == 2;
        std::string source_iid;
        std::string check_iid;
        bool frame_ok = false;
        bool pin_connect_ok = false;
        if(tools_added){
            source->setPropertyString("Folder", temp_dir.toStdString());
            source->setPropertyString("Format", "*.png");
            source_iid = source->iid();
            check_iid = check->iid();
            pin_connect_ok = document.connectPins(source_iid, "CurrentIndex", check_iid, "Condition")
                && document.flowEdgeCount(0) == 1;
            frame_ok = document.runFrame();
        }

        agv::studio::SchemeMeta scheme = document.schemeMeta();
        scheme.name = "Self-check Scheme";
        document.setSchemeMeta(scheme);
        agv::studio::FlowMeta flow_meta = document.flowMeta(0);
        flow_meta.retry = 4;
        document.setFlowMeta(0, flow_meta);
        const int before_flow_count = document.flowCount();
        const int created_index = document.createFlow("Self-check Process");
        const bool flow_created = created_index == before_flow_count && document.flowCount() == before_flow_count + 1
            && document.flowNodeCount(created_index) == 0;
        const bool flow_deleted = document.deleteFlow(created_index) && document.flowCount() == before_flow_count;
        document.setCurrentFlow(0);
        const QByteArray data = document.serialize();

        StudioDocument restored;
        restored.loadToolboxPlugins(plugin_dir);
        const bool loaded = restored.load(data);
        const int restored_edges = restored.flowEdgeCount(0);
        const auto* restored_source = restored.findTool(source_iid);
        const int source_x = restored_source != nullptr ? restored_source->propertyInt("ui.x").value_or(-1) : -1;
        const std::string source_name = restored_source != nullptr ? restored_source->nameCopy() : std::string();
        const bool restored_run_ok = loaded && restored.runFrame();
        restored.disconnectPins(check_iid, "Condition");
        const bool pin_disconnect_ok = loaded && restored.flowEdgeCount(0) == 0;
        const bool pin_reconnect_ok = loaded
            && restored.connectPins(source_iid, "CurrentIndex", check_iid, "Condition")
            && restored.flowEdgeCount(0) == 1;

        // 启动空流程的保存/打开往返：不应凭空生成工具节点。
        StudioDocument blank;
        const QByteArray blank_data = blank.serialize();
        StudioDocument blank_restored;
        const bool blank_roundtrip = startup_blank && blank.flowCount() == 1 && blank.tools().empty()
            && blank_restored.load(blank_data) && blank_restored.flowCount() == 1 && blank_restored.tools().empty();

        const bool data_pass = !data.isEmpty() && loaded && restored.tools().size() == 2;
        const bool edge_pass = restored_edges == 1 && source_x == 120 && source_name == "IMAGE_SOURCE_01";
        const bool meta_ok = restored.schemeMeta().name == "Self-check Scheme" && restored.flowMeta(0).retry == 4;
        const bool pass = tools_added && frame_ok && pin_connect_ok && data_pass && edge_pass && restored_run_ok
            && pin_disconnect_ok && pin_reconnect_ok && flow_created && flow_deleted && meta_ok && blank_roundtrip;
        std::fprintf(stderr, "[selftest] frame=%d tools=%d loaded=%d edges=%d name=%s x=%d flow_crud=%d blank=%d -> %s\n",
            frame_ok ? 1 : 0, tool_count, loaded ? 1 : 0, restored_edges, source_name.c_str(), source_x,
            (flow_created && flow_deleted) ? 1 : 0, blank_roundtrip ? 1 : 0, pass ? "PASS" : "FAIL");
        QDir(temp_dir).removeRecursively();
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
        // 工具名称编辑（ToolViewModel::setToolName）：UTF-8 中文生效，空名与同流程重名被拒绝。
        int name_changed_count = 0;
        agv::toolbox::CoreToolViewModel name_model(tool, nullptr, [&name_changed_count](){
            ++name_changed_count;
        });
        const QString chinese_name = QString::fromUtf8("\xE5\x9B\xBE\xE5\x83\x8F\xE6\xBA\x90_\xE4\xB8\xAD\xE6\x96\x87");
        const bool rename_ok = name_model.setToolName(chinese_name);
        const bool chinese_ok = rename_ok && tool->nameCopy() == chinese_name.toStdString();
        const bool empty_rejected = !name_model.setToolName(QStringLiteral("   "))
            && tool->nameCopy() == chinese_name.toStdString();
        agv::core::Tool* second_tool = document.addPluginTool("image-source-tool", "IMAGE_SOURCE", "", 400, 140);
        const bool duplicate_rejected = second_tool != nullptr
            && !name_model.setToolName(QString::fromStdString(second_tool->nameCopy()))
            && tool->nameCopy() == chinese_name.toStdString();
        // 插件 QWidget 属性面板的名称编辑行：编辑完成写回 Tool::name，宿主回调收到通知，拒绝时恢复原名。
        agv::core::Tool* async_tool = document.addPluginTool("async-exec-tool", "ASYNC_EXEC", "", 520, 140);
        bool rename_notified = false;
        document.setToolNameChangedHandler([&rename_notified](){
            rename_notified = true;
        });
        QWidget* plugin_panel = nullptr;
        if(async_tool != nullptr){
            plugin_panel = document.createPluginPanel(QStringLiteral("async-exec-tool"), async_tool, nullptr);
        }
        QLineEdit* name_edit = nullptr;
        if(plugin_panel != nullptr){
            for(QLineEdit* edit : plugin_panel->findChildren<QLineEdit*>()){
                if(edit->text() == QString::fromStdString(async_tool->nameCopy())){
                    name_edit = edit;
                    break;
                }
            }
        }
        const QString panel_name = QString::fromUtf8("\xE5\xBC\x82\xE6\xAD\xA5\xE6\x89\xA7\xE8\xA1\x8C");
        bool panel_rename_ok = false;
        if(name_edit != nullptr){
            name_edit->setText(panel_name);
            QMetaObject::invokeMethod(name_edit, "editingFinished", Qt::DirectConnection);
            panel_rename_ok = rename_notified && async_tool->nameCopy() == panel_name.toStdString()
                && name_edit->text() == panel_name;
        }
        bool panel_reject_ok = false;
        if(name_edit != nullptr){
            name_edit->setText(chinese_name);
            QMetaObject::invokeMethod(name_edit, "editingFinished", Qt::DirectConnection);
            panel_reject_ok = async_tool->nameCopy() == panel_name.toStdString()
                && name_edit->text() == panel_name;
        }
        if(plugin_panel != nullptr){
            delete plugin_panel;
        }
        const bool name_ok = chinese_ok && empty_rejected && duplicate_rejected && name_changed_count == 1
            && panel_rename_ok && panel_reject_ok;
        const bool pass = run_ok && total == 1 && index == 0 && file_name.has_value() && *file_name == "img_0.png"
            && image_ok && name_ok;
        std::fprintf(stderr, "[toolbox-selftest] run=%d total=%d index=%d file=%s image_ok=%d name_ok=%d -> %s\n",
            run_ok ? 1 : 0, total, index, file_name.has_value() ? file_name->c_str() : "(null)", image_ok ? 1 : 0,
            name_ok ? 1 : 0, pass ? "PASS" : "FAIL");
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
            }else if(arg == "--ui-editor"){
                options.ui_editor = true;
            }else if(arg == "--lang" && i + 1 < args.size()){
                options.language = args.at(i + 1);
            }else if(arg.startsWith("--lang=")){
                options.language = arg.mid(7);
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

    const CommandLine options = ParseCommandLine(app.arguments());
    const bool zh_active = options.language != QStringLiteral("en") && options.language != QStringLiteral("en_US");

    // 默认加载中文翻译：源码保留英文源文（tr()/qsTr()），界面显示中文。
    // 全部翻译器集中持有，运行时切换语言时统一装卸，实现 QML 界面即时中英切换。
    std::vector<std::unique_ptr<QTranslator>> zh_translators;
    const QStringList qm_name_filter = {QStringLiteral("*_zh_CN.qm")};
    const QStringList qm_files = QDir(QStringLiteral(":/i18n")).entryList(qm_name_filter, QDir::Files, QDir::Name);
    for(const QString& qm_file : qm_files){
        auto translator = std::make_unique<QTranslator>();
        const bool loaded = translator->load(QStringLiteral(":/i18n/") + qm_file);
        std::fprintf(stderr, "[i18n] %s loaded=%d\n", qm_file.toUtf8().constData(), loaded ? 1 : 0);
        if(loaded){
            zh_translators.push_back(std::move(translator));
        }
    }
    bool zh_installed = false;
    auto applyZhTranslators = [&zh_translators, &zh_installed](bool active){
        if(active == zh_installed) return;
        for(const auto& translator : zh_translators){
            if(active) QCoreApplication::installTranslator(translator.get());
            else QCoreApplication::removeTranslator(translator.get());
        }
        zh_installed = active;
    };
    applyZhTranslators(zh_active);

    QGuiApplication::setApplicationName("AGV Studio");
    QGuiApplication::setOrganizationName("AgileVision");
    qInstallMessageHandler(StudioMessageHandler);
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
    context->setContextProperty("startUiEditor", options.ui_editor);
    context->setContextProperty("startVerdictCollapsed", options.collapse_verdict);
    context->setContextProperty("startCanvasZoom", options.canvas_zoom);
    context->setContextProperty("startPanMode", options.pan_mode);
    context->setContextProperty("startFullExit", options.fullscreen_exit);
    context->setContextProperty("startFlowMenu", options.flow_menu);
    shell.loadMain();
    if(shell.quickWidget()->status() == QQuickWidget::Error){
        return -1;
    }
    controller.setLanguage(zh_active ? QStringLiteral("zh_CN") : QStringLiteral("en"));
    // 界面语言切换：装卸中文翻译器并触发 QML 绑定重新求值，保持默认中文、可即时切英文。
    QObject::connect(&controller, &agv::studio::StudioController::uiLanguageChangeRequested, &app,
        [&](const QString& locale){
            applyZhTranslators(locale == QStringLiteral("zh_CN"));
            controller.confirmUiLanguage(locale);
            if(QQmlEngine* engine = shell.quickWidget()->rootContext()->engine()){
                engine->retranslate();
            }
            std::fprintf(stderr, "[i18n] switch to %s\n", locale.toUtf8().constData());
        });
    shell.resize(1520, 900);
    shell.show();

    // 允许重复传入 --add-tool：依次添加并错开节点坐标，便于验证多工具联动与数据源选择。
    for(int i = 0; i < options.add_tools.size(); ++i){
        controller.addTool(options.add_tools.at(i), QString(), QString(), 80 + i * 190, 140);
    }

    if(options.scheme_view){
        controller.switchFlow(-1);
    }
    if(options.ui_editor){
        controller.setUiMode(QStringLiteral("ui"));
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
