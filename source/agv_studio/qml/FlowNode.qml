import QtQuick
import AgvUiKit 1.0

// 画布节点：132px 宽，头部 36px + 每个引脚行 18px。
// 所有工具统一品牌青；仅选中节点用琥珀高亮。输入/输出引脚按类型数量动态布局。
Item {
    id: node
    property string nodeId: ""
    property string nodeType: ""
    property string nodeIcon: ""
    property string nodeName: ""
    property string nodeSub: ""
    property var inputs: []
    property var outputs: []
    property bool selected: false
    property bool panMode: false
    property bool hovered: false
    property bool dragging: false
    property bool connectMode: false
    property int hoverRow: -1
    property string hoverDot: ""
    property string connectHoverNode: ""
    property string connectHoverPin: ""
    property string selectedPinDir: ""
    property string selectedPinKey: ""
    property var canvasItem: null
    property real worldWidth: Theme.canvasWidth
    property real worldHeight: Theme.canvasHeight

    signal selectRequested(string id)
    signal moved(string id, int x, int y)
    signal connectStarted(string id, string pinKey, real sceneX, real sceneY)
    signal connectMoved(real sceneX, real sceneY)
    signal connectFinished()
    signal connectCanceled()
    signal pinSelected(string id, string dir, string pinKey)

    readonly property int rowCount: Math.max(1, Math.max(inputs.length, outputs.length))
    readonly property int nodeHeight: Theme.pinNodeHeight(rowCount)
    readonly property color accentColor: selected ? Theme.selection : Theme.brand
    readonly property color borderColor: selected ? Theme.selection : (hovered && !panMode ? Theme.brand : Theme.strokeStrong)

    width: Theme.nodeWidth
    height: nodeHeight
    z: selected ? 3 : (hovered ? 2 : 1)

    function pinHit(x, y) {
        if(y < Theme.nodeHeaderHeight + Theme.nodePinPad)
            return null
        var index = Math.floor((y - Theme.nodeHeaderHeight - Theme.nodePinPad) / Theme.nodePinRowHeight)
        if(index < 0 || index >= rowCount)
            return null
        var input = index < inputs.length ? inputs[index] : null
        var output = index < outputs.length ? outputs[index] : null
        var dir = ""
        var pin = null
        var dot = false
        if(input !== null && x <= 11){
            dir = "in"
            pin = input
            dot = true
        }else if(output !== null && x >= width - 11){
            dir = "out"
            pin = output
            dot = true
        }
        return { row: index, dir: dir, pin: pin, dot: dot }
    }

    function updateHover(x, y) {
        var hit = pinHit(x, y)
        hoverRow = hit !== null ? hit.row : -1
        hoverDot = (hit !== null && hit.dot) ? (hit.dir + ":" + hit.pin.key) : ""
    }

    // 点击引脚圆点或引脚行时解析出对应的 SinkPin / SourcePin。
    function hitPin(x, y) {
        var hit = pinHit(x, y)
        if(hit === null)
            return null
        if(hit.dot && hit.dir !== "")
            return { dir: hit.dir, key: hit.pin.key }
        var row = hit.row
        if(row < inputs.length)
            return { dir: "in", key: inputs[row].key }
        if(row < outputs.length)
            return { dir: "out", key: outputs[row].key }
        return null
    }

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 3
        radius: 8
        color: "#000000"
        opacity: selected ? 0.5 : 0.32
    }

    Rectangle {
        id: body
        anchors.fill: parent
        radius: 8
        border.width: selected ? 3 : 2
        border.color: node.borderColor
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.bgPanel }
            GradientStop { position: 1; color: Theme.bgSubtle }
        }
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }

        Item {
            id: header
            x: 0
            y: 0
            width: parent.width
            height: Theme.nodeHeaderHeight

            Rectangle {
                id: iconBox
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                width: 24
                height: 24
                radius: 5
                color: node.selected ? Theme.selectionTint : Theme.bgSubtle
                border.width: 2
                border.color: node.accentColor
                AgvIcon {
                    anchors.centerIn: parent
                    width: 14
                    height: 14
                    name: node.nodeIcon.length > 0 ? node.nodeIcon : "layers"
                    color: node.accentColor
                }
            }
            Column {
                x: 40
                width: parent.width - 48
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1
                Text {
                    width: parent.width
                    text: node.nodeName
                    color: Theme.fgStrong
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: node.nodeSub
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.strokeSubtle
            }
        }

        Repeater {
            model: node.rowCount
            delegate: Item {
                x: 0
                y: Theme.nodeHeaderHeight + Theme.nodePinPad + index * Theme.nodePinRowHeight
                width: node.width
                height: Theme.nodePinRowHeight

                readonly property var inputPin: index < node.inputs.length ? node.inputs[index] : null
                readonly property var outputPin: index < node.outputs.length ? node.outputs[index] : null
                readonly property bool rowHot: node.hoverRow === index
                readonly property bool inputTarget: node.connectHoverNode === node.nodeId &&
                    node.connectHoverPin === (inputPin !== null ? inputPin.key : "")
                readonly property bool inputHover: inputPin !== null && node.hoverDot === "in:" + inputPin.key
                readonly property bool outputHover: outputPin !== null && node.hoverDot === "out:" + outputPin.key
                readonly property bool inputSelected: inputPin !== null &&
                    node.selectedPinDir === "in" && node.selectedPinKey === inputPin.key
                readonly property bool outputSelected: outputPin !== null &&
                    node.selectedPinDir === "out" && node.selectedPinKey === outputPin.key

                Rectangle {
                    visible: inputPin !== null
                    x: -6
                    y: 2
                    width: 14
                    height: 14
                    radius: 7
                    color: Theme.bgCanvas
                    z: -1
                }
                Rectangle {
                    visible: inputPin !== null
                    x: -4
                    y: 4
                    width: 10
                    height: 10
                    radius: 5
                    color: (inputTarget || inputHover) ? Theme.warning :
                        (inputSelected ? Theme.selection : (inputPin !== null && inputPin.linked ? Theme.brand : Theme.bgPanel))
                    border.width: inputSelected ? 3 : 2
                    border.color: (inputTarget || inputHover) ? Theme.warning :
                        (inputSelected ? Theme.selection : (node.selected ? Theme.selection : Theme.brand))
                    scale: inputTarget || inputHover || inputSelected ? 1.35 : 1
                    Behavior on scale { NumberAnimation { duration: Theme.tFast } }
                    Behavior on color { ColorAnimation { duration: Theme.tFast } }
                }
                Text {
                    visible: inputPin !== null
                    x: 10
                    width: parent.width / 2 - 14
                    anchors.verticalCenter: parent.verticalCenter
                    text: inputPin !== null ? inputPin.name : ""
                    color: inputSelected ? Theme.selection : (node.hoverRow === index ? Theme.fgStrong : Theme.fgMuted)
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }
                Text {
                    visible: outputPin !== null
                    x: parent.width / 2 + 4
                    width: parent.width / 2 - 14
                    anchors.verticalCenter: parent.verticalCenter
                    text: outputPin !== null ? outputPin.name : ""
                    color: outputSelected ? Theme.selection : (node.hoverRow === index ? Theme.fgStrong : Theme.fgMuted)
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                }
                Rectangle {
                    visible: outputPin !== null
                    x: parent.width - 8
                    y: 2
                    width: 14
                    height: 14
                    radius: 7
                    color: Theme.bgCanvas
                    z: -1
                }
                Rectangle {
                    visible: outputPin !== null
                    x: parent.width - 6
                    y: 4
                    width: 10
                    height: 10
                    radius: 5
                    color: outputHover ? Theme.warning :
                        (outputSelected ? Theme.selection : (outputPin !== null && outputPin.linked ? Theme.brand : Theme.bgPanel))
                    border.width: outputSelected ? 3 : 2
                    border.color: outputHover ? Theme.warning :
                        (outputSelected ? Theme.selection : (node.selected ? Theme.selection : Theme.brand))
                    scale: outputHover || outputSelected ? 1.35 : 1
                    Behavior on scale { NumberAnimation { duration: Theme.tFast } }
                    Behavior on color { ColorAnimation { duration: Theme.tFast } }
                }
            }
        }
    }

    Rectangle {
        visible: node.selected
        anchors.fill: parent
        anchors.margins: -5
        radius: 14
        color: "transparent"
        border.width: 2
        border.color: Theme.alpha(Theme.selection, 0.14)
    }
    Rectangle {
        visible: node.selected
        anchors.fill: parent
        anchors.margins: -3
        radius: 11
        color: "transparent"
        border.width: 1
        border.color: Theme.alpha(Theme.selection, 0.38)
    }

    transform: Translate { y: node.hovered && !node.dragging && !node.panMode ? -2 : 0 }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: !node.panMode
        hoverEnabled: true
        preventStealing: true
        acceptedButtons: Qt.LeftButton
        cursorShape: node.panMode ? Qt.ArrowCursor :
            (node.connectMode ? Qt.CrossCursor :
            (mouse.pressed && mouse.dragMode ? Qt.ClosedHandCursor :
            (node.hoverDot !== "" ? Qt.CrossCursor :
            (node.hoverRow >= 0 ? Qt.ArrowCursor : Qt.SizeAllCursor))))
        property bool dragMode: false
        property bool pinPress: false
        property string pressedPinDir: ""
        property string pressedPinKey: ""
        property bool moved: false
        property real pressX: 0
        property real pressY: 0
        property real startX: 0
        property real startY: 0

        function scenePoint(mx, my) {
            var p = mapToItem(null, mx, my)
            return Qt.point(p.x, p.y)
        }

        onEntered: {
            node.hovered = true
            node.updateHover(mouse.x, mouse.y)
        }
        onExited: {
            node.hovered = false
            if(!pressed && !node.connectMode){
                node.hoverRow = -1
                node.hoverDot = ""
            }
        }
        onPositionChanged: function(m) {
            node.updateHover(m.x, m.y)
            if(node.connectMode){
                var sp = scenePoint(m.x, m.y)
                node.connectMoved(sp.x, sp.y)
                return
            }
            if(!pressed || !dragMode)
                return
            var p = mapToItem(node.parent, m.x, m.y)
            var dx = p.x - pressX
            var dy = p.y - pressY
            if(!node.dragging && Math.abs(dx) + Math.abs(dy) > 4)
                node.dragging = true
            if(node.dragging){
                var nx = Math.max(0, Math.min(node.worldWidth - node.width, startX + dx))
                var ny = Math.max(0, Math.min(node.worldHeight - node.height, startY + dy))
                if(node.canvasItem !== null)
                    node.canvasItem.moveNodeTo(node.nodeId, Math.round(nx), Math.round(ny))
            }
        }
        onPressed: function(m) {
            var hit = node.pinHit(m.x, m.y)
            if(hit !== null && hit.dot && hit.dir === "out"){
                node.pinSelected(node.nodeId, "out", hit.pin.key)
                node.connectMode = true
                node.forceActiveFocus()
                var sp = scenePoint(m.x, m.y)
                node.connectStarted(node.nodeId, hit.pin.key, sp.x, sp.y)
                return
            }
            if(hit !== null && hit.dot && hit.dir === "in"){
                pinPress = true
                pressedPinDir = "in"
                pressedPinKey = hit.pin.key
                return
            }
            if(hit !== null){
                pinPress = true
                return
            }
            var p = mapToItem(node.parent, m.x, m.y)
            pressX = p.x
            pressY = p.y
            startX = node.x
            startY = node.y
            dragMode = true
            moved = false
            node.dragging = false
            node.forceActiveFocus()
        }
        onReleased: function(m) {
            const wasConnecting = node.connectMode
            const wasDragging = node.dragging
            const wasDrag = dragMode
            const wasPinPress = pinPress
            const pressedDir = pressedPinDir
            const pressedKey = pressedPinKey
            const tappedPin = node.hitPin(m.x, m.y)
            node.connectMode = false
            node.dragging = false
            dragMode = false
            pinPress = false
            pressedPinDir = ""
            pressedPinKey = ""
            if(wasConnecting){
                node.updateHover(m.x, m.y)
                node.connectFinished()
                return
            }
            if(wasPinPress && pressedKey !== ""){
                node.pinSelected(node.nodeId, pressedDir, pressedKey)
                return
            }
            if(wasDrag){
                if(wasDragging)
                    node.moved(node.nodeId, Math.round(node.x), Math.round(node.y))
                else if(tappedPin !== null)
                    node.pinSelected(node.nodeId, tappedPin.dir, tappedPin.key)
                else
                    node.selectRequested(node.nodeId)
            }
        }
        onCanceled: {
            if(node.connectMode){
                node.connectMode = false
                node.connectCanceled()
            }
            dragMode = false
            pinPress = false
            pressedPinDir = ""
            pressedPinKey = ""
            node.dragging = false
        }
    }

    Keys.onPressed: function(event) {
        if(event.key === Qt.Key_Left || event.key === Qt.Key_Right ||
            event.key === Qt.Key_Up || event.key === Qt.Key_Down){
            var step = (event.modifiers & Qt.ShiftModifier) ? 10 : 2
            var nx = node.x
            var ny = node.y
            if(event.key === Qt.Key_Left)
                nx -= step
            else if(event.key === Qt.Key_Right)
                nx += step
            else if(event.key === Qt.Key_Up)
                ny -= step
            else if(event.key === Qt.Key_Down)
                ny += step
            nx = Math.max(0, Math.min(node.worldWidth - node.width, nx))
            ny = Math.max(0, Math.min(node.worldHeight - node.height, ny))
            if(node.canvasItem !== null)
                node.canvasItem.moveNodeTo(node.nodeId, nx, ny)
            node.moved(node.nodeId, nx, ny)
            event.accepted = true
        }else if(event.key === Qt.Key_Return || event.key === Qt.Key_Enter){
            node.selectRequested(node.nodeId)
            event.accepted = true
        }
    }
}
