import QtQuick
import AgvUiKit 1.0

// 运行画面中的单个控件：按 control.type 渲染不同 HMI 元素，
// 编辑态提供选中描边、8 个缩放手柄、拖动移动与双击设置入口。
Item {
    id: item
    property var control: ({})
    /// @brief 运行态展示数据（来自 StudioController.uiRuntimeValues）：显示模式携带绑定数据，编辑模式为空。
    property var runtimeValue: undefined
    property bool editable: true
    property bool selected: false
    property bool drawing: false
    signal clicked(string id)
    signal doubleClicked(string id)
    signal moveFinished(string id, int x, int y)
    signal resizeFinished(string id, int x, int y, int w, int h)

    x: control.x !== undefined ? control.x : 0
    y: control.y !== undefined ? control.y : 0
    width: control.w !== undefined ? control.w : 100
    height: control.h !== undefined ? control.h : 40
    z: control.z !== undefined ? control.z : 2

    readonly property var props: control.prop !== undefined ? control.prop : ({})
    readonly property string controlId: control.id !== undefined ? String(control.id) : ""
    readonly property var liveValue: runtimeValue !== undefined && runtimeValue !== null ? runtimeValue : ({})
    readonly property bool liveStatusAvailable: liveValue.ok !== undefined
    readonly property bool liveStatusOk: liveValue.ok === true
    readonly property color statusColor: (liveStatusAvailable && !liveStatusOk)
        ? UiEditorStyle.parseColor(strValue("ngColor", "#FF2020"), Theme.danger)
        : UiEditorStyle.parseColor(strValue("okColor", "#00E000"), Theme.success)
    function propValue(key, fallback) {
        return props[key] !== undefined ? props[key] : fallback
    }
    function strValue(key, fallback) {
        return String(propValue(key, fallback))
    }

    // ---------- 图像控件：齿轮工件 + 十字线 + 检测框 + 尺寸标注 ----------
    Canvas {
        id: imageCanvas
        anchors.fill: parent
        visible: control.type === "image"
        renderTarget: Canvas.FramebufferObject
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height, cx = w / 2, cy = h / 2
            const g = UiEditorStyle.parseColor(strValue("graphic", "#3EE6A8"), Theme.brand)
            ctx.fillStyle = UiEditorStyle.parseColor(strValue("bg", "#182A36"), Theme.bgCanvas)
            ctx.fillRect(0, 0, w, h)
            const outer = Math.min(w, h) * 0.34
            // 齿轮外轮廓：以 24 齿交替半径绘制
            ctx.beginPath()
            for(let i = 0; i <= 48; ++i){
                const a = Math.PI * 2 * i / 48
                const r = i % 2 === 0 ? outer : outer * 0.92
                const px = cx + Math.cos(a) * r, py = cy + Math.sin(a) * r
                if(i === 0) ctx.moveTo(px, py)
                else ctx.lineTo(px, py)
            }
            ctx.closePath()
            ctx.fillStyle = "#1B2E3B"
            ctx.fill()
            ctx.strokeStyle = g
            ctx.lineWidth = 1.2
            ctx.stroke()
            // 同心圆
            const rings = [0.78, 0.57, 0.34, 0.11]
            for(let k = 0; k < rings.length; ++k){
                ctx.beginPath()
                ctx.arc(cx, cy, outer * rings[k], 0, Math.PI * 2)
                ctx.strokeStyle = g
                ctx.lineWidth = 1.3
                ctx.stroke()
            }
            // 水平 / 垂直中心线
            ctx.setLineDash([6, 4])
            ctx.strokeStyle = g
            ctx.lineWidth = 0.9
            if(propValue("hLine", true)){
                ctx.beginPath()
                ctx.moveTo(cx - outer * 1.05, cy)
                ctx.lineTo(cx + outer * 1.05, cy)
                ctx.stroke()
            }
            if(propValue("vLine", true)){
                ctx.beginPath()
                ctx.moveTo(cx, cy - outer * 1.05)
                ctx.lineTo(cx, cy + outer * 1.05)
                ctx.stroke()
            }
            ctx.setLineDash([])
            // 检测框
            ctx.strokeStyle = g
            ctx.lineWidth = 1.4
            ctx.strokeRect(cx - outer * 0.42, cy - outer * 0.42, outer * 0.84, outer * 0.84)
            // 蓝色尺寸标注
            ctx.strokeStyle = "#66B3FF"
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(cx + outer * 0.42, cy - outer * 0.3)
            ctx.lineTo(cx + outer * 1.05, cy - outer * 0.3)
            ctx.moveTo(cx + outer * 1.05, cy - outer * 0.36)
            ctx.lineTo(cx + outer * 1.05, cy + outer * 0.36)
            ctx.moveTo(cx + outer * 0.42, cy + outer * 0.3)
            ctx.lineTo(cx + outer * 1.05, cy + outer * 0.3)
            ctx.stroke()
            ctx.fillStyle = "#8DEFF1"
            ctx.font = "10px Consolas"
            ctx.fillText(strValue("source", "CAM_01"), 10, 18)
        }
    }

    // ---------- 3D 图像控件 ----------
    Item {
        anchors.fill: parent
        visible: control.type === "image3d"
        Rectangle {
            anchors.fill: parent
            color: "#12212D"
            border.width: 1
            border.color: "#2E5364"
        }
        Canvas {
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.7, 120)
            height: Math.min(parent.height * 0.7, 100)
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                const w = width, h = height, cx = w / 2
                ctx.strokeStyle = "#8DEFF1"
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(cx, 8)
                ctx.lineTo(w - 8, h * 0.3)
                ctx.lineTo(cx, h * 0.55)
                ctx.lineTo(8, h * 0.3)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(8, h * 0.3)
                ctx.lineTo(8, h * 0.7)
                ctx.lineTo(cx, h - 8)
                ctx.lineTo(w - 8, h * 0.7)
                ctx.lineTo(w - 8, h * 0.3)
                ctx.moveTo(cx, h * 0.55)
                ctx.lineTo(cx, h - 8)
                ctx.stroke()
            }
        }
        Text {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            anchors.horizontalCenter: parent.horizontalCenter
            text: strValue("surface", "<NULL>")
            color: "#8DEFF1"
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
    }

    // ---------- 分组标签 / 装饰条 ----------
    Rectangle {
        anchors.fill: parent
        visible: control.type === "group"
        color: propValue("bar", false)
            ? UiEditorStyle.parseColor(strValue("bg", "#0D4C8B"), Theme.brand)
            : (propValue("fillBg", false) ? UiEditorStyle.parseColor(strValue("bg", "#0D4C8B"), Theme.brandTint) : "transparent")
        border.width: propValue("bar", false) ? 0 : 1
        border.color: UiEditorStyle.parseColor(strValue("bg", "#0D4C8B"), Theme.brand)
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.top: parent.top
            anchors.topMargin: 8
            visible: !propValue("bar", false)
            text: strValue("text", "")
            color: UiEditorStyle.parseColor(strValue("color", "#FF2020"), Theme.brandInk)
            font.family: strValue("font", Theme.fontUi)
            font.pixelSize: Math.max(8, Number(propValue("size", 20)) * 0.55)
            font.weight: Font.Bold
        }
    }

    // ---------- 状态文本（OK / NG） ----------
    Rectangle {
        anchors.fill: parent
        visible: control.type === "statusText"
        color: Theme.alpha(item.statusColor, 0.09)
        Text {
            anchors.fill: parent
            anchors.margins: 4
            text: item.liveStatusAvailable
                ? (item.liveStatusOk ? strValue("okText", "OK") : strValue("ngText", "NG"))
                : strValue("okText", "OK")
            color: item.statusColor
            font.family: strValue("font", Theme.fontUi)
            font.pixelSize: Math.max(10, Number(propValue("size", 56)) * 0.55)
            font.weight: Font.Bold
            horizontalAlignment: UiEditorStyle.alignFlag(strValue("hAlign", "center"), false)
            verticalAlignment: UiEditorStyle.alignFlag(strValue("vAlign", "center"), true)
            elide: Text.ElideRight
        }
    }

    // ---------- 数值文本 ----------
    Rectangle {
        anchors.fill: parent
        visible: control.type === "numberText"
        color: Qt.rgba(214 / 255, 233 / 255, 248 / 255, 0.55)
        border.width: propValue("showBorder", true) ? 1 : 0
        border.color: UiEditorStyle.parseColor(strValue("borderColor", "#2B6BC9"), Theme.strokeBase)
        Text {
            anchors.fill: parent
            anchors.margins: 4
            text: item.liveValue.text !== undefined ? String(item.liveValue.text) : strValue("text", "")
            color: UiEditorStyle.parseColor(strValue("color", "#0000FF"), Theme.brandInk)
            font.family: strValue("font", Theme.fontUi)
            font.pixelSize: Math.max(10, Number(propValue("size", 22)) * 0.55)
            font.weight: Font.DemiBold
            horizontalAlignment: UiEditorStyle.alignFlag(strValue("hAlign", "left"), false)
            verticalAlignment: UiEditorStyle.alignFlag(strValue("vAlign", "center"), true)
            elide: Text.ElideRight
        }
    }

    // ---------- 按钮类（启动 / 消息 / 工具） ----------
    Rectangle {
        id: buttonSurface
        anchors.fill: parent
        visible: ["startButton", "messageButton", "toolButton"].indexOf(control.type) >= 0
        color: UiEditorStyle.parseColor(
            strValue("defaultColor", "#D9EFC0"), UiEditorStyle.hmiButtonBg)
        border.width: propValue("bevel", true) ? 2 : 0
        border.color: "#6E8A52"
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            visible: propValue("bevel", true)
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.55)
        }
        Text {
            anchors.fill: parent
            text: control.type === "startButton" ? strValue("startText", "Run") : strValue("text", "Button")
            color: UiEditorStyle.parseColor(strValue("textColor", "#FF2020"), Theme.danger)
            font.family: strValue("font", Theme.fontUi)
            font.pixelSize: Math.max(10, Number(propValue("size", 22)) * 0.55)
            font.weight: Font.Bold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    // ---------- 编辑态外框：悬停虚线 / 选中品牌色实线 + 手柄 ----------
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: item.selected ? 2 : (moveArea.containsMouse ? 1 : 0)
        border.color: item.selected ? Theme.brand : Theme.alpha(Theme.brand, 0.75)
        visible: item.selected || moveArea.containsMouse
        z: 15
    }

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.top
        anchors.bottomMargin: 2
        width: Math.max(80, Math.min(190, strValue("id", "CTRL").length * 7 + 66))
        height: 18
        radius: 3
        color: Theme.brand
        visible: item.selected
        z: 30
        Text {
            anchors.centerIn: parent
            text: controlId + " · " + item.width + "×" + item.height
            color: Theme.fgOnPrimary
            font.family: Theme.fontMono
            font.pixelSize: 10
            font.weight: Font.DemiBold
        }
    }

    Repeater {
        model: item.selected
            ? ["nw", "n", "ne", "e", "se", "s", "sw", "w"]
            : []
        delegate: Rectangle {
            property string handleName: modelData
            width: UiEditorStyle.handleSize
            height: UiEditorStyle.handleSize
            radius: 2
            color: Theme.bgPanel
            border.width: 2
            border.color: Theme.brand
            z: 40
            x: handleName.indexOf("w") >= 0 ? -4 : (handleName.indexOf("e") >= 0 ? item.width - 4 : item.width / 2 - 4)
            y: handleName.indexOf("n") >= 0 ? -4 : (handleName.indexOf("s") >= 0 ? item.height - 4 : item.height / 2 - 4)
            MouseArea {
                id: handleArea
                anchors.fill: parent
                property point pressPos
                property point originPos
                property size originSize
                cursorShape: handleName === "nw" || handleName === "se" ? Qt.SizeFDiagCursor
                    : (handleName === "ne" || handleName === "sw" ? Qt.SizeBDiagCursor
                    : (handleName === "n" || handleName === "s" ? Qt.SizeVerCursor : Qt.SizeHorCursor))
                onPressed: function(mouse) {
                    pressPos = Qt.point(mouse.x, mouse.y)
                    originPos = Qt.point(item.x, item.y)
                    originSize = Qt.size(item.width, item.height)
                    mouse.accepted = true
                }
                onPositionChanged: function(mouse) {
                    if(!pressed) return
                    const dx = mouse.x - pressPos.x
                    const dy = mouse.y - pressPos.y
                    let nx = originPos.x, ny = originPos.y
                    let nw = originSize.width, nh = originSize.height
                    if(handleName.indexOf("w") >= 0){ nx = originPos.x + dx; nw = originSize.width - dx }
                    if(handleName.indexOf("e") >= 0){ nw = originSize.width + dx }
                    if(handleName.indexOf("n") >= 0){ ny = originPos.y + dy; nh = originSize.height - dy }
                    if(handleName.indexOf("s") >= 0){ nh = originSize.height + dy }
                    item.x = Math.max(0, Math.round(nx))
                    item.y = Math.max(0, Math.round(ny))
                    item.width = Math.max(24, Math.round(nw))
                    item.height = Math.max(16, Math.round(nh))
                }
                onReleased: item.resizeFinished(controlId, item.x, item.y, item.width, item.height)
            }
        }
    }

    // ---------- 选中 / 移动 ----------
    MouseArea {
        id: moveArea
        anchors.fill: parent
        hoverEnabled: item.editable && !item.drawing
        enabled: item.editable && !item.drawing
        z: 20
        property point pressPos
        property point originPos
        onPressed: function(mouse) {
            pressPos = Qt.point(mouse.x, mouse.y)
            originPos = Qt.point(item.x, item.y)
            item.clicked(controlId)
            mouse.accepted = true
        }
        onPositionChanged: function(mouse) {
            if(!pressed) return
            item.x = Math.max(0, Math.round(originPos.x + mouse.x - pressPos.x))
            item.y = Math.max(0, Math.round(originPos.y + mouse.y - pressPos.y))
        }
        onReleased: item.moveFinished(controlId, item.x, item.y)
        onDoubleClicked: item.doubleClicked(controlId)
    }

    onControlChanged: imageCanvas.requestPaint()
    onWidthChanged: imageCanvas.requestPaint()
    onHeightChanged: imageCanvas.requestPaint()
}
