import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Dialogs
import AgvStudio

// AGV Studio 主窗口：8px 外边距的仪器舱 + 三段式主区 + 结果坞 + 状态条。
Window {
    id: window
    width: 1520
    height: 900
    minimumWidth: 1180
    minimumHeight: 760
    visible: true
    color: Theme.bgBody
    title: "AGV Studio · " + studio.projectName

    property bool toolsCollapsed: false
    property bool propsCollapsed: false

    Component.onCompleted: {
        if(startLight)
            Theme.dark = false
    }

    function saveProjectAction() {
        if(studio.projectPath.length > 0)
            studio.saveProject(studio.projectPath)
        else
            saveDialog.open()
    }

    Canvas {
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            var g1 = ctx.createRadialGradient(width * 0.5, -height * 0.12, 10, width * 0.5, -height * 0.12, width * 0.65)
            g1.addColorStop(0, "rgba(45,226,230,0.10)")
            g1.addColorStop(1, "rgba(0,0,0,0)")
            ctx.fillStyle = g1
            ctx.fillRect(0, 0, width, height)
            var g2 = ctx.createRadialGradient(width * 0.92, height * 0.08, 10, width * 0.92, height * 0.08, width * 0.42)
            g2.addColorStop(0, "rgba(155,140,255,0.08)")
            g2.addColorStop(1, "rgba(0,0,0,0)")
            ctx.fillStyle = g2
            ctx.fillRect(0, 0, width, height)
        }
    }

    Rectangle {
        id: appCard
        anchors.fill: parent
        anchors.margins: 8
        radius: 12
        color: Theme.bgApp
        border.width: 2
        border.color: Theme.strokeStrong
        clip: true

        AppBar {
            id: appBar
            width: parent.width
            height: 60
            onRunClicked: studio.toggleRun()
            onStopClicked: studio.stopRun()
            onSaveRequested: window.saveProjectAction()
            onNewRequested: studio.newProject()
            onOpenRequested: openDialog.open()
            onSaveAsRequested: saveDialog.open()
            onCloseRequested: window.close()
            onExitRequested: Qt.quit()
            onThemeToggled: Theme.dark = !Theme.dark
        }

        RowLayout {
            id: mainGrid
            anchors.top: appBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: dockRow.top
            anchors.bottomMargin: 4
            spacing: 8

            ToolboxPanel {
                id: toolbox
                Layout.fillHeight: true
                Layout.preferredWidth: implicitWidth
                expandedWidth: 190
                collapsedWidth: 38
                collapsed: window.toolsCollapsed
                onCollapseClicked: window.toolsCollapsed = !window.toolsCollapsed
                onAddRequested: function(type, name, prefix, x, y) {
                    flow.addTool(type, name, prefix, x, y)
                }
            }

            FlowCanvasPanel {
                id: flow
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 320
                running: studio.running
                onNodeSelected: {
                    if(flow.autoFold)
                        window.propsCollapsed = false
                }
                onCanvasClicked: {
                    if(flow.autoFold)
                        window.propsCollapsed = true
                }
                onToolsShouldCollapse: window.toolsCollapsed = true
                onPropsShouldExpand: window.propsCollapsed = false
            }

            PropertyPanel {
                id: props
                Layout.fillHeight: true
                Layout.preferredWidth: implicitWidth
                expandedWidth: 306
                collapsedWidth: 38
                collapsed: window.propsCollapsed
                onCollapseClicked: window.propsCollapsed = !window.propsCollapsed
            }
        }

        RowLayout {
            id: dockRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: statusBar.top
            height: 318
            spacing: 8

            ImageViewDock {
                // 图像坞按 13:10 分配弹性宽度，与设计稿的 minmax 比例一致。
                Layout.preferredWidth: Math.round((dockRow.width - 16 - 218) * 13 / 23)
                Layout.fillHeight: true
            }
            VerdictDock {
                Layout.preferredWidth: 218
                Layout.fillHeight: true
            }
            HistoryDock {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }

        StatusBarView {
            id: statusBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 34
        }

        ToastBanner {
            id: toast
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 48
            z: 100
        }
    }

    Connections {
        target: studio
        function onToastRequested(text) { toast.show(text) }
    }

    Shortcut { sequence: "Ctrl+B"; onActivated: window.toolsCollapsed = !window.toolsCollapsed }
    Shortcut { sequence: "Ctrl+I"; onActivated: window.propsCollapsed = !window.propsCollapsed }
    Shortcut { sequence: "Ctrl+N"; onActivated: studio.newProject() }
    Shortcut { sequence: "Ctrl+O"; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+S"; onActivated: window.saveProjectAction() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: saveDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: window.close() }

    FileDialog {
        id: openDialog
        title: "打开工程"
        nameFilters: ["AGV 流程 (*.agvflow)", "所有文件 (*)"]
        onAccepted: studio.openProject(selectedFile.toString())
    }

    FileDialog {
        id: saveDialog
        title: "保存方案"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "agvflow"
        nameFilters: ["AGV 流程 (*.agvflow)"]
        onAccepted: studio.saveProject(selectedFile.toString())
    }
}
