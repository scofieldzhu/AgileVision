import QtQuick
import AgvUiKit 1.0

// 运行画面编辑区：点阵舞台 + 900×536 画板 + 控件渲染 + 拖拽绘制。
// 画板背景色属于被编辑的 HMI 界面，由工具栏「背景色」切换，与外壳主题解耦。
Rectangle {
    id: canvas
    color: Theme.bgCanvas
    border.width: 0

    property var controls: []
    property var runtimeValues: ({})
    property bool editable: true
    property string selectedId: ""
    property string drawType: ""
    property color screenColor: UiEditorStyle.screenLightBg
    property real zoom: 1.0
    property int layerCount: controls.length

    signal selectRequested(string id)
    signal settingsRequested(string id)
    signal drawFinished(string type, int x, int y, int w, int h)
    signal moveFinished(string id, int x, int y)
    signal resizeFinished(string id, int x, int y, int w, int h)
    signal cancelDrawRequested()

    readonly property color dotColor: screenColor === UiEditorStyle.screenLightBg
        ? UiEditorStyle.screenLightDot : UiEditorStyle.screenDarkDot
    readonly property var selectedControl: {
        for(let i = 0; i < controls.length; ++i){
            if(controls[i].id === selectedId) return controls[i]
        }
        return ({})
    }

    // ---------- 顶部提示条 ----------
    Rectangle {
        id: canvasBar
        anchors.top: parent.top
        width: parent.width
        height: UiEditorStyle.canvasBarHeight
        visible: canvas.editable
        color: Theme.bgPanel
        border.width: 0
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Theme.strokeSubtle
        }
        Row {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 7
            Rectangle {
                width: 6
                height: 6
                radius: 3
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.brand
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: canvas.drawType.length > 0
                    ? qsTr("Drawing ") + UiEditorStyle.controlMeta(canvas.drawType).title
                    : qsTr("Edit Mode")
                color: Theme.brandInk
                font.family: Theme.fontUi
                font.pixelSize: Theme.fs2xs
                font.weight: Font.DemiBold
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: canvas.drawType.length > 0
                    ? qsTr("Drag to draw on the screen  ·  Right-click or Esc to cancel")
                    : qsTr("Click to select  ·  Drag to move  ·  Double-click for settings")
                color: Theme.fgMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fs2xs
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 14
            Text {
                text: UiEditorStyle.screenWidth + " × " + UiEditorStyle.screenHeight
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
            Text {
                text: qsTr("Grid") + " " + UiEditorStyle.gridSize + " px"
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
            Text {
                text: qsTr("Layers") + " " + canvas.layerCount
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }

    // ---------- 点阵舞台 ----------
    Flickable {
        id: stage
        anchors.top: canvas.editable ? canvasBar.bottom : parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: canvas.editable ? canvasFoot.top : parent.bottom
        contentWidth: Math.max(width, frame.width + 56)
        contentHeight: Math.max(height, frame.height + 52)
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        // 点阵背景
        Rectangle {
            anchors.fill: parent
            color: Theme.bgCanvas
        }
        Canvas {
            anchors.fill: parent
            visible: canvas.editable
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = canvas.dotColor
                for(let y = 9; y < height; y += 18){
                    for(let x = 9; x < width; x += 18){
                        ctx.fillRect(x, y, 1, 1)
                    }
                }
            }
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onVisibleChanged: if(visible) requestPaint()
        }

        // 标尺
        Row {
            x: frame.x + 12
            y: frame.y + 6
            spacing: 44
            visible: canvas.editable
            Repeater {
                model: ["0", "200", "400", "600", "800"]
                Text {
                    text: modelData
                    color: Theme.fgFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                }
            }
        }
        Column {
            x: frame.x + 6
            y: frame.y + 56
            spacing: 48
            visible: canvas.editable
            Repeater {
                model: ["0", "100", "200", "300", "400", "500"]
                Text {
                    text: modelData
                    color: Theme.fgFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                }
            }
        }

        // 缩放后的画板容器
        Item {
            id: frame
            x: Math.max(28, (stage.width - UiEditorStyle.screenWidth * canvas.zoom) / 2)
            y: 26
            width: UiEditorStyle.screenWidth * canvas.zoom
            height: UiEditorStyle.screenHeight * canvas.zoom

            Rectangle {
                id: screen
                width: UiEditorStyle.screenWidth
                height: UiEditorStyle.screenHeight
                scale: canvas.zoom
                transformOrigin: Item.TopLeft
                color: canvas.screenColor
                border.width: 2
                border.color: Theme.strokeStrong
                radius: 3
                clip: true

                // 画板内点阵
                Canvas {
                    anchors.fill: parent
                    visible: canvas.editable
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        ctx.fillStyle = canvas.dotColor
                        for(let y = 8; y < height; y += 16){
                            for(let x = 8; x < width; x += 16){
                                ctx.fillRect(x, y, 1, 1)
                            }
                        }
                    }
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onVisibleChanged: if(visible) requestPaint()
                }

                Repeater {
                    model: canvas.controls
                    UiControlItem {
                        control: modelData
                        runtimeValue: canvas.editable ? undefined : canvas.runtimeValues[modelData.id]
                        editable: canvas.editable
                        selected: canvas.editable && canvas.selectedId === modelData.id
                        drawing: canvas.editable && canvas.drawType.length > 0
                        onClicked: function(id) { canvas.selectRequested(id) }
                        onDoubleClicked: function(id) { canvas.settingsRequested(id) }
                        onMoveFinished: function(id, x, y) { canvas.moveFinished(id, x, y) }
                        onResizeFinished: function(id, x, y, w, h) { canvas.resizeFinished(id, x, y, w, h) }
                    }
                }

                // 绘制幽灵框
                Rectangle {
                    id: ghost
                    visible: false
                    color: Theme.alpha(Theme.brand, 0.12)
                    border.width: 2
                    border.color: Theme.brand
                    z: 80
                    Text {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.margins: 3
                        text: ghost.width + " × " + ghost.height
                        color: Theme.brandInk
                        font.family: Theme.fontMono
                        font.pixelSize: 10
                    }
                }

                // 空白区域点击：清除选中（z 置于控件之下，不拦截控件交互）
                MouseArea {
                    anchors.fill: parent
                    z: -5
                    enabled: canvas.editable
                    onClicked: function(mouse) {
                        if(canvas.drawType.length === 0 && mouse.button === Qt.LeftButton)
                            canvas.selectRequested("")
                    }
                }

                // 绘制捕获层
                MouseArea {
                    id: screenMouse
                    anchors.fill: parent
                    z: 70
                    enabled: canvas.editable
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: canvas.editable && canvas.drawType.length > 0 ? Qt.CrossCursor : Qt.ArrowCursor
                    property point origin
                    onPressed: function(mouse) {
                        if(mouse.button === Qt.RightButton){
                            canvas.cancelDrawRequested()
                            mouse.accepted = false
                            return
                        }
                        if(canvas.drawType.length > 0){
                            origin = Qt.point(mouse.x, mouse.y)
                            ghost.x = origin.x
                            ghost.y = origin.y
                            ghost.width = 0
                            ghost.height = 0
                            ghost.visible = true
                            mouse.accepted = true
                        }else{
                            // 编辑态透传给下层控件，由控件自身处理选中、拖动与缩放。
                            mouse.accepted = false
                        }
                    }
                    onPositionChanged: function(mouse) {
                        if(canvas.drawType.length === 0 || !pressed) return
                        const x = Math.min(origin.x, mouse.x)
                        const y = Math.min(origin.y, mouse.y)
                        ghost.x = Math.max(0, x)
                        ghost.y = Math.max(0, y)
                        ghost.width = Math.min(UiEditorStyle.screenWidth - ghost.x, Math.abs(mouse.x - origin.x))
                        ghost.height = Math.min(UiEditorStyle.screenHeight - ghost.y, Math.abs(mouse.y - origin.y))
                    }
                    onReleased: function(mouse) {
                        if(canvas.drawType.length === 0) return
                        const type = canvas.drawType
                        const w = Math.max(60, Math.round(ghost.width))
                        const h = Math.max(32, Math.round(ghost.height))
                        const x = Math.min(Math.round(ghost.x), UiEditorStyle.screenWidth - w)
                        const y = Math.min(Math.round(ghost.y), UiEditorStyle.screenHeight - h)
                        ghost.visible = false
                        canvas.drawFinished(type, x, y, w, h)
                    }
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                radius: 6
                color: "transparent"
                border.width: 1
                border.color: Theme.alpha(Theme.brand, 0.25)
                z: -1
            }
        }
    }

    // ---------- 底部信息条 ----------
    Rectangle {
        id: canvasFoot
        anchors.bottom: parent.bottom
        width: parent.width
        height: UiEditorStyle.canvasFootHeight
        visible: canvas.editable
        color: Theme.bgPanel
        readonly property var sel: canvas.selectedControl
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 1
            color: Theme.strokeSubtle
        }
        Text {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            text: canvas.selectedId.length > 0
                ? qsTr("Selected") + ": " + canvas.selectedId + "   X " + (canvasFoot.sel.x || 0) + "   Y " + (canvasFoot.sel.y || 0)
                  + "   W " + (canvasFoot.sel.w || 0) + "   H " + (canvasFoot.sel.h || 0)
                : qsTr("Selected") + ": " + qsTr("None")
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Ctrl+Drag copy  ·  Delete remove  ·  Arrow keys nudge")
            color: Theme.fgFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
    }
}
