import QtQuick

// 画布节点：104×58，统一青色顶条/图标盒/引脚；仅选中节点使用琥珀高亮。
Item {
    id: node
    property string nodeId: ""
    property string nodeType: "capture"
    property string nodeName: ""
    property string nodeSub: ""
    property bool selected: false
    property bool hovered: false
    property bool panMode: false
    property bool dragging: false
    property var canvasItem: null
    property real worldWidth: Theme.canvasWidth
    property real worldHeight: Theme.canvasHeight
    signal selectRequested(string id)
    signal moved(string id, int x, int y)

    width: Theme.nodeWidth
    height: Theme.nodeHeight
    z: selected ? 3 : (hovered ? 2 : 1)

    readonly property color selectionColor: Theme.selection
    readonly property color accentColor: selected ? selectionColor : Theme.brand
    readonly property color borderColor: selected ? selectionColor : (hovered && !panMode ? Theme.brand : Theme.strokeStrong)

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

        Rectangle {
            x: selected ? 9 : 10
            width: parent.width - (selected ? 18 : 20)
            height: 3
            radius: 2
            color: node.accentColor
        }
        Rectangle {
            id: iconBox
            x: selected ? 7 : 8
            anchors.verticalCenter: parent.verticalCenter
            width: 30
            height: 30
            radius: 5
            color: node.selected ? Theme.selectionTint : Theme.bgSubtle
            border.width: 2
            border.color: node.accentColor
            AgvIcon {
                anchors.centerIn: parent
                width: 16
                height: 16
                name: node.nodeType
                color: node.accentColor
            }
        }
        Column {
            x: 46
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 52
            spacing: 2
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
                font.family: Theme.fontMono
                font.pixelSize: 9
                font.letterSpacing: 0.5
                elide: Text.ElideRight
            }
        }

        // 左右引脚：外圈光晕 + 实心圆
        Rectangle {
            x: -5
            y: 25
            width: 9
            height: 9
            radius: 4.5
            color: Theme.bgPanel
            border.width: 2
            border.color: node.accentColor
        }
        Rectangle {
            x: -8
            y: 22
            width: 15
            height: 15
            radius: 7.5
            color: "transparent"
            border.width: 1
            border.color: node.accentColor
            opacity: node.selected ? 0.45 : 0.28
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: -5
            y: 25
            width: 9
            height: 9
            radius: 4.5
            color: Theme.bgPanel
            border.width: 2
            border.color: node.accentColor
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: -8
            y: 22
            width: 15
            height: 15
            radius: 7.5
            color: "transparent"
            border.width: 1
            border.color: node.accentColor
            opacity: node.selected ? 0.45 : 0.28
        }
    }

    Rectangle {
        visible: node.selected
        anchors.fill: parent
        anchors.margins: -3
        radius: 11
        color: "transparent"
        border.width: 1
        border.color: Theme.alpha(Theme.selection, 0.32)
    }

    transform: Translate { y: node.hovered && !node.dragging && !node.panMode ? -2 : 0 }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: !node.panMode
        hoverEnabled: true
        preventStealing: true
        cursorShape: mouse.pressed ? Qt.ClosedHandCursor : Qt.SizeAllCursor
        property real pressX: 0
        property real pressY: 0
        property real startX: 0
        property real startY: 0
        property bool active: false

        onEntered: node.hovered = true
        onExited: node.hovered = false
        onEnabledChanged: if(!enabled) node.hovered = false
        onPressed: function(m) {
            var p = mapToItem(node.parent, m.x, m.y)
            pressX = p.x
            pressY = p.y
            startX = node.x
            startY = node.y
            active = true
            node.dragging = false
            node.forceActiveFocus()
        }
        onPositionChanged: function(m) {
            if(!active)
                return
            var p = mapToItem(node.parent, m.x, m.y)
            var dx = p.x - pressX
            var dy = p.y - pressY
            if(!node.dragging && Math.abs(dx) + Math.abs(dy) > 4)
                node.dragging = true
            if(node.dragging){
                var nx = Math.max(0, Math.min(node.worldWidth - node.width, startX + dx))
                var ny = Math.max(0, Math.min(node.worldHeight - node.height, startY + dy))
                if(node.canvasItem !== null){
                    node.canvasItem.moveNodeTo(node.nodeId, Math.round(nx), Math.round(ny))
                }
            }
        }
        onReleased: {
            if(node.dragging)
                node.moved(node.nodeId, Math.round(node.x), Math.round(node.y))
            else
                node.selectRequested(node.nodeId)
            active = false
            node.dragging = false
        }
    }

    Keys.onPressed: function(event) {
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
        else if(event.key === Qt.Key_Return || event.key === Qt.Key_Enter){
            node.selectRequested(node.nodeId)
            event.accepted = true
            return
        }else{
            return
        }
        nx = Math.max(0, Math.min(node.worldWidth - node.width, nx))
        ny = Math.max(0, Math.min(node.worldHeight - node.height, ny))
        if(node.canvasItem !== null)
            node.canvasItem.moveNodeTo(node.nodeId, nx, ny)
        node.moved(node.nodeId, nx, ny)
        event.accepted = true
    }
}
