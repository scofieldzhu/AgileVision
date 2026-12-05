/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: main.cpp  
 *   Copyright (c) 2024-2024 scofieldzhu
 *  
 *   MIT License
 */

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include "studio_controller.h"
#include "studio_document.h"
#include "agile_vision/core/tool.h"
#include <QQuickWindow>
#include <QTimer>
#include <QImage>
#include <QDir>
#include <QStandardPaths>
#include <QLoggingCategory>
#include <cstdio>
#include <string>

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
        bool autoplay = false;
        bool light_theme = false;
    };

    /// @brief 无界面自检：跑一帧真实 Process，再做拓扑序列化往返。
    int RunSelfTest()
    {
        using agv::studio::FrameResult;
        using agv::studio::StudioDocument;

        StudioDocument document;
        const bool frame_ok = document.runFrame();
        const FrameResult frame = document.lastFrame();
        const int tool_count = static_cast<int>(document.tools().size());
        const QByteArray data = document.serialize();

        StudioDocument restored;
        const bool loaded = restored.load(data);
        int restored_edges = 0;
        for(auto* tool : restored.tools()){
            const auto* const_tool = static_cast<const agv::core::Tool*>(tool);
            for(const char* key : {"In", "In2"}){
                const auto* sink = const_tool->getSinkPin(key);
                if(sink != nullptr && sink->source() != nullptr){
                    ++restored_edges;
                }
            }
        }
        const auto* locate = restored.findTool("n2");
        const int locate_x = locate != nullptr ? locate->propertyInt("ui.x").value_or(-1) : -1;
        const std::string locate_name = locate != nullptr ? locate->name() : std::string();

        const bool frame_pass = frame_ok && frame.valid && frame.frame == 1285 && tool_count == 6;
        const bool data_pass = !data.isEmpty() && loaded && restored.tools().size() == 6;
        const bool edge_pass = restored_edges == 6 && locate_x == 158 && locate_name == "LOCATE_01";
        const bool pass = frame_pass && data_pass && edge_pass;
        std::fprintf(stderr, "[selftest] frame=%d ok=%d score=%.2f tools=%d bytes=%d loaded=%d restored=%d edges=%d name=%s x=%d -> %s\n",
            frame.frame, frame.ok ? 1 : 0, frame.score, tool_count, static_cast<int>(data.size()), loaded ? 1 : 0,
            static_cast<int>(restored.tools().size()), restored_edges, locate_name.c_str(), locate_x,
            pass ? "PASS" : "FAIL");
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
            }else if(arg == "--autoplay"){
                options.autoplay = true;
            }else if(arg == "--light"){
                options.light_theme = true;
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
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("AGV Studio");
    QGuiApplication::setOrganizationName("AgileVision");
    qInstallMessageHandler(StudioMessageHandler);

    const CommandLine options = ParseCommandLine(app.arguments());
    if(options.self_test){
        return RunSelfTest();
    }

    // 控制器先于引擎构造：引擎析构会触发 QML 对象销毁，此时文档仍需有效。
    agv::studio::StudioController controller;

    QQuickStyle::setStyle("Basic");
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("studio", &controller);
    engine.rootContext()->setContextProperty("startLight", options.light_theme);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [](){ QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("AgvStudio", "Main");
    if(engine.rootObjects().isEmpty()){
        return -1;
    }

    if(options.autoplay){
        QTimer::singleShot(350, &app, [&controller](){ controller.toggleRun(); });
    }

    if(!options.screenshot_path.isEmpty()){
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        if(window == nullptr){
            return -2;
        }
        QTimer::singleShot(options.screenshot_delay_ms, &app, [&app, window, options](){
            const QImage frame = window->grabWindow();
            QDir().mkpath(QFileInfo(options.screenshot_path).absolutePath());
            if(frame.save(options.screenshot_path)){
                std::fprintf(stderr, "[shot] %s %dx%d\n", options.screenshot_path.toUtf8().constData(), frame.width(), frame.height());
            }
            app.quit();
        });
    }
    return app.exec();
}
