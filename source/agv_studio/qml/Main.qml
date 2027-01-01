import QtQuick
import AgvUiKit 1.0
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Dialogs
import AgvStudio

// AGV Studio 主窗口：8px 外边距的仪器舱 + 三段式主区 + 结果坞 + 状态条。
Item {
    id: window
    signal closeRequested()

    property bool toolsCollapsed: false
    property bool propsCollapsed: false
    property bool uiEditorMode: startUiEditor
    property bool verdictCollapsed: startVerdictCollapsed
    property string fullPanel: ""
    property var dragTool: ({})
    property point dragPos: Qt.point(0, 0)
    property bool toolDragging: false
    readonly property bool textEditing: {
        var item = Window.window ? Window.window.activeFocusItem : null
        return item !== null && String(item).indexOf("Text") >= 0
    }
    property real verdictWidth: verdictCollapsed ? 38 : 260
    Behavior on verdictWidth { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }

    Component.onCompleted: {
        if(startLight)
            Theme.dark = false
    }

    // 截图/回归测试用：启动后直接进入指定全屏面板。
    Timer {
        interval: 400
        running: startFullPanel.length > 0
        repeat: false
        onTriggered: window.toggleFullscreen(startFullPanel)
    }
    Timer {
        interval: 1100
        running: startFullPanel.length > 0 && startFullExit
        repeat: false
        onTriggered: window.exitFullscreen()
    }

    function setBodyMode(mode) {
        window.uiEditorMode = mode === "ui"
        studio.setUiMode(mode)
    }

    function controlTypeById(id) {
        for(var i = 0; i < studio.uiControls.length; ++i){
            if(studio.uiControls[i].id === id)
                return studio.uiControls[i].type
        }
        return "image"
    }

    function saveProjectAction() {
        if(studio.projectPath.length > 0)
            studio.saveProject(studio.projectPath)
        else
            saveDialog.open()
    }

    function toggleFullscreen(name) {
        if(name !== "canvas")
            return
        if(fullPanel === name){
            exitFullscreen()
            return
        }
        exitFullscreen()
        flow.fullscreen = true
        flow.parent = fullLayer
        fullPanel = name
    }

    function exitFullscreen() {
        if(fullPanel === "")
            return
        flow.fullscreen = false
        flow.parent = flowHost
        fullPanel = ""
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.bgBody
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
            onRunOnceClicked: studio.runOnce()
            onToggleLoopClicked: studio.toggleLoop()
            onSaveRequested: window.saveProjectAction()
            onNewRequested: studio.newProject()
            onOpenRequested: openDialog.open()
            onSaveAsRequested: saveDialog.open()
            onCloseRequested: window.closeRequested()
            onExitRequested: Qt.quit()
            onThemeToggled: Theme.dark = !Theme.dark
            bodyMode: window.uiEditorMode ? "ui" : "flow"
            onBodyModeChanged: window.setBodyMode(appBar.bodyMode)
        }

        // Body 容器：流程编辑（三栏）与用户界面编辑面板互斥显示。
        Item {
            id: bodyHost
            anchors.top: appBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: statusBar.top
            anchors.bottomMargin: 4

            RowLayout {
                id: mainGrid
                anchors.fill: parent
                visible: !window.uiEditorMode
                enabled: visible
                spacing: 8

            ToolboxPanel {
                id: toolbox
                Layout.fillHeight: true
                Layout.preferredWidth: implicitWidth
                // 工具盒 : 属性面板 : 流程图 ≈ 1 : 1.5 : 4（共 6.5 份）。
                expandedWidth: Math.max(180, Math.round((mainGrid.width - 16) / 6.5))
                collapsedWidth: 38
                collapsed: window.toolsCollapsed
                onCollapseClicked: window.toolsCollapsed = !window.toolsCollapsed
                onAddRequested: function(type, name, prefix, x, y) {
                    flow.addTool(type, name, prefix, x, y)
                }
                onToolDragStarted: function(type, name, prefix, icon, sceneX, sceneY) {
                    window.dragTool = { type: type, name: name, prefix: prefix, icon: icon }
                    window.dragPos = Qt.point(sceneX, sceneY)
                    window.toolDragging = true
                }
                onToolDragMoved: function(sceneX, sceneY) {
                    window.dragPos = Qt.point(sceneX, sceneY)
                }
                onToolDragFinished: function(sceneX, sceneY) {
                    window.dragPos = Qt.point(sceneX, sceneY)
                    window.toolDragging = false
                    if(!flow.dropToolAtScene(sceneX, sceneY, window.dragTool))
                        studio.notify(qsTr("Drag a tool onto the canvas"))
                }
                onToolDragCanceled: window.toolDragging = false
            }

            Item {
                id: flowHost
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 320

                FlowCanvasPanel {
                    id: flow
                    width: parent.width
                    height: parent.height
                    running: studio.running
                    fullscreen: window.fullPanel === "canvas"
                    onCanvasClicked: {
                        if(flow.autoFold)
                            window.propsCollapsed = true
                    }
                    onToolsShouldCollapse: window.toolsCollapsed = true
                    onPropsShouldExpand: window.propsCollapsed = false
                    onFullscreenToggled: window.toggleFullscreen("canvas")
                }
            }

            PropertyPanel {
                id: props
                Layout.fillHeight: true
                Layout.preferredWidth: implicitWidth
                // 属性面板为工具盒的 1.5 倍，流程图占 4 份。
                expandedWidth: Math.max(180, Math.round((mainGrid.width - 16) * 1.5 / 6.5))
                collapsedWidth: 38
                collapsed: window.propsCollapsed
                onCollapseClicked: window.propsCollapsed = !window.propsCollapsed
            }
            }

            UiEditorPanel {
                id: uiEditor
                anchors.fill: parent
                visible: window.uiEditorMode
                enabled: visible
                active: visible
                textEditing: window.textEditing
                onNotifyRequested: studio.notify(text)
                onSettingsRequested: function(id, values) {
                    settingsDialog.controlId = id
                    settingsDialog.controlType = window.controlTypeById(id)
                    settingsDialog.values = values
                    settingsDialog.open = true
                }
                onDialogLinkPicked: function(id, key) {
                    if(settingsDialog.open && settingsDialog.controlId === id)
                        settingsDialog.setField("link", key)
                }
            }
        }

        RowLayout {
            id: dockRow
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: statusBar.top
            height: 0
            visible: false
            spacing: 8

            VerdictDock {
                id: verdictDock
                Layout.preferredWidth: window.verdictWidth
                Layout.fillHeight: true
                collapsed: window.verdictCollapsed
                onCollapseClicked: window.verdictCollapsed = !window.verdictCollapsed
            }
        }

        StatusBarView {
            id: statusBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 34
        }

        // 全屏面板层：把同一个面板实例移入/移出，保留缩放、选中与视图状态。
        Item {
            id: fullLayer
            anchors.fill: parent
            anchors.margins: 12
            z: 300
            visible: window.fullPanel !== ""

            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                radius: 16
                color: "transparent"
                border.width: 1
                border.color: Theme.alpha(Theme.brand, 0.35)
            }
        }

        // 工具箱拖拽跟随幽灵
        Item {
            id: dragGhost
            visible: window.toolDragging
            z: 600
            width: 142
            height: 36
            x: window.dragPos.x - appCard.x - width / 2
            y: window.dragPos.y - appCard.y - height / 2

            Rectangle {
                anchors.fill: parent
                radius: 8
                color: Theme.bgPanel
                border.width: 2
                border.color: Theme.brand
                opacity: 0.96
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: 10
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.alpha(Theme.brand, 0.3)
                }
            }
            Row {
                anchors.centerIn: parent
                spacing: 8
                AgvIcon {
                    width: 16
                    height: 16
                    name: window.dragTool.icon !== undefined && window.dragTool.icon.length > 0
                        ? window.dragTool.icon : "layers"
                    color: Theme.brand
                }
                Text {
                    text: window.dragTool.name !== undefined ? qsTr(window.dragTool.name) : ""
                    color: Theme.fgStrong
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    font.weight: Font.DemiBold
                }
            }
        }

        UiSettingsDialog {
            id: settingsDialog
            onAccepted: function(id, values) {
                if(uiEditor.applySettings(id, values))
                    settingsDialog.open = false
            }
            onRejected: settingsDialog.open = false
            onBrowseRequested: function(key) {
                if(key !== "link")
                    return
                const current = settingsDialog.liveValues[key] !== undefined
                    ? String(settingsDialog.liveValues[key]) : ""
                const formatText = settingsDialog.liveValues["format"] !== undefined
                    ? String(settingsDialog.liveValues["format"]) : ""
                uiEditor.openLinkPickerForDialog(settingsDialog.controlId, settingsDialog.controlType, formatText, current)
            }
        }

        ToastBanner {
            id: toast
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 48
            z: 400
        }
    }

    Connections {
        target: studio
        function onToastRequested(text) { toast.show(text) }
        function onUiModeChanged() { window.uiEditorMode = studio.uiMode === "ui" }
    }

    Shortcut { sequence: "Ctrl+U"; onActivated: window.setBodyMode(window.uiEditorMode ? "flow" : "ui") }
    Shortcut { sequence: "Ctrl+B"; onActivated: window.toolsCollapsed = !window.toolsCollapsed }
    Shortcut { sequence: "Ctrl+I"; onActivated: window.propsCollapsed = !window.propsCollapsed }
    Shortcut { sequence: "Ctrl+N"; onActivated: studio.newProject() }
    Shortcut { sequence: "Ctrl+O"; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+S"; onActivated: window.saveProjectAction() }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: saveDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: window.closeRequested() }
    Shortcut {
        sequence: "Delete"
        enabled: studio.selectedEdge !== "" && !window.textEditing
        onActivated: studio.deleteSelectedEdge()
    }
    Shortcut {
        sequence: "Backspace"
        enabled: studio.selectedEdge !== "" && !window.textEditing
        onActivated: studio.deleteSelectedEdge()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if(window.fullPanel !== "")
                window.exitFullscreen()
            else if(flow.panMode)
                flow.setPanMode(false)
        }
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open Project")
        nameFilters: [qsTr("AGV Flow (*.agvflow)"), qsTr("All Files (*)")]
        onAccepted: studio.openProject(selectedFile.toString())
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Save Scheme")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "agvflow"
        nameFilters: [qsTr("AGV Flow (*.agvflow)")]
        onAccepted: studio.saveProject(selectedFile.toString())
    }
}
