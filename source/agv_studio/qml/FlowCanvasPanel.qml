import QtQuick
import QtQuick.Controls

// 流程画布：多流程切换 / 缩放平移 / 全屏 / 760×340 世界坐标中的节点与连线。
Rectangle {
    id: panel
    property bool running: false
    property bool autoFold: false
    property bool fullscreen: false
    property bool panMode: false
    property bool gridVisible: true
    property real zoom: 1
    property string selectedId: studio.selectedId
    property var edgeList: studio.edges
    readonly property bool schemeView: studio.currentFlow < 0
    readonly property var flowOptions: {
        var options = [{ index: -1, name: "", meta: "方案", current: schemeView }]
        var list = studio.flows
        for(var i = 0; i < list.length; ++i){
            options.push({
                index: list[i].index,
                name: list[i].name,
                meta: list[i].nodeCount + " 节点",
                current: !schemeView && list[i].current
            })
        }
        return options
    }

    signal canvasClicked()
    signal toolsShouldCollapse()
    signal propsShouldExpand()
    signal fullscreenToggled()

    // 世界尺寸：以可视区为基准，缩放越小世界越大；平移模式下预留 1.5 倍活动空间。
    readonly property real worldW: Math.max(760, (flick.width - 32) * (panMode ? 1.5 : 1) / zoom)
    readonly property real worldH: Math.max(340, (flick.height - 32) * (panMode ? 1.5 : 1) / zoom)

    color: Theme.bgPanel
    border.width: 1
    border.color: Theme.strokeBase
    radius: Theme.rPanel
    clip: true

    function rebuildNodes() {
        var list = studio.nodes
        nodeModel.clear()
        for(var i = 0; i < list.length; ++i)
            nodeModel.append(list[i])
        wires.requestPaint()
    }

    function moveNodeTo(id, x, y) {
        for(var i = 0; i < nodeModel.count; ++i){
            if(nodeModel.get(i).id === id){
                nodeModel.setProperty(i, "x", x)
                nodeModel.setProperty(i, "y", y)
                wires.requestPaint()
                return
            }
        }
    }

    function addTool(type, name, prefix, x, y) {
        studio.addTool(type, name, prefix, Math.round(x), Math.round(y))
        if(autoFold)
            panel.toolsShouldCollapse()
    }

    // 工具箱拖拽落点：scene 坐标 -> 画布世界坐标，超出舞台则拒绝。
    function dropToolAtScene(sceneX, sceneY, info) {
        if(info === undefined || info === null)
            return false
        var stagePoint = stage.mapFromItem(null, sceneX, sceneY)
        if(stagePoint.x < 0 || stagePoint.y < 0 || stagePoint.x > stage.width || stagePoint.y > stage.height)
            return false
        var p = canvas.mapFromItem(null, sceneX, sceneY)
        var x = Math.max(0, Math.min(worldW - Theme.nodeWidth, p.x - Theme.nodeWidth / 2))
        var y = Math.max(0, Math.min(worldH - Theme.nodeHeight, p.y - Theme.nodeHeight / 2))
        addTool(info.type, info.name, info.prefix, x, y)
        return true
    }

    function setZoom(value) {
        var z = Math.max(0.4, Math.min(2, value))
        panel.zoom = Math.round(z * 100) / 100
    }
    function zoomIn() { setZoom(panel.zoom + 0.1) }
    function zoomOut() { setZoom(panel.zoom - 0.1) }
    function autoLayout() {
        var cols = Math.max(2, Math.min(6, Math.floor((worldW - 32 + 44) / 148)))
        studio.autoLayout(cols)
    }
    function fitCanvas() {
        var z = Math.min((stage.width - 32) / Theme.canvasWidth, (stage.height - 32) / Theme.canvasHeight, 1.6)
        setZoom(Math.max(0.4, z))
        flick.contentX = 0
        flick.contentY = 0
        studio.notify("画布已适应窗口 " + Math.round(panel.zoom * 100) + "%")
    }
    function setPanMode(on) {
        panel.panMode = on
        studio.notify(on ? "平移模式：按住左键拖动视角" : "已退出平移，恢复节点编辑")
    }

    Component.onCompleted: {
        rebuildNodes()
        if(startCanvasZoom > 0)
            setZoom(startCanvasZoom)
        if(startPanMode)
            setPanMode(true)
        if(startFlowMenu)
            flowMenu.open()
    }
    Connections {
        target: studio
        function onNodesChanged() { panel.rebuildNodes() }
        function onSelectedChanged() {
            if(panel.autoFold && studio.selectedTool.valid)
                panel.propsShouldExpand()
        }
    }

    ListModel { id: nodeModel }

    Shortcut { sequence: "Ctrl+="; onActivated: panel.zoomIn() }
    Shortcut { sequence: "Ctrl+-"; onActivated: panel.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: panel.fitCanvas() }

    // ---------- 工具栏 ----------
    Item {
        id: toolbar
        width: parent.width
        height: 44

        Row {
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            ChipButton { text: "新建流程"; onClicked: studio.createFlow() }
            ChipButton { text: "删除流程"; danger: true; onClicked: studio.deleteFlow() }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: "自动排列"
                onClicked: {
                    if(nodeModel.count === 0)
                        studio.notify("当前没有可排列的工具")
                    else
                        panel.autoLayout()
                }
            }
            ChipButton {
                text: "网格"
                active: panel.gridVisible
                onClicked: panel.gridVisible = !panel.gridVisible
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton { text: "删除节点"; danger: true; onClicked: studio.deleteSelected() }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton { text: "−"; onClicked: panel.zoomOut() }
            Text {
                width: 42
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter
                text: Math.round(panel.zoom * 100) + "%"
                color: Theme.brandInk
                font.family: Theme.fontMono
                font.pixelSize: Theme.fsXs
                font.weight: Font.DemiBold
            }
            ChipButton { text: "+"; onClicked: panel.zoomIn() }
            ChipButton { text: "适应"; onClicked: panel.fitCanvas() }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: "平移"
                iconName: "pan"
                active: panel.panMode
                onClicked: panel.setPanMode(!panel.panMode)
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: panel.fullscreen ? "退出全屏" : "全屏"
                onClicked: panel.fullscreenToggled()
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: "自动收起"
                active: panel.autoFold
                onClicked: panel.autoFold = !panel.autoFold
            }
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: nodeModel.count + " 节点 · " + panel.edgeList.length + " 连线"
            color: Theme.fgFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
            font.letterSpacing: 0.4
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
    }

    // ---------- 阶段条：流程切换 ----------
    Rectangle {
        id: caption
        y: toolbar.height
        width: parent.width
        height: 36
        color: Theme.bgSubtle

        Rectangle {
            id: led
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: 7
            height: 7
            radius: 3.5
            color: Theme.brand
            SequentialAnimation on opacity {
                running: true
                loops: Animation.Infinite
                NumberAnimation { from: 1; to: 0.45; duration: 1200; easing.type: Easing.InOutQuad }
                NumberAnimation { from: 0.45; to: 1; duration: 1200; easing.type: Easing.InOutQuad }
            }
        }
        Rectangle {
            id: stageBadge
            x: led.x + 17
            anchors.verticalCenter: parent.verticalCenter
            width: badgeText.implicitWidth + 16
            height: 20
            radius: 4
            color: Theme.brand
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: panel.schemeView ? "SCHEME" : "PROCESS FLOW"
                color: Theme.fgOnPrimary
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
                font.weight: Font.Bold
                font.letterSpacing: 1.6
            }
        }

        Rectangle {
            id: flowSwitchBtn
            x: stageBadge.x + stageBadge.width + 10
            anchors.verticalCenter: parent.verticalCenter
            width: panel.schemeView ? 132 : flowRow.implicitWidth + 18
            height: 26
            radius: Theme.rMd
            color: flowMenu.opened ? Theme.bgSelected : Theme.bgPanel
            border.width: panel.schemeView ? 0 : 2
            border.color: flowMenu.opened || flowMouse.containsMouse ? Theme.brand : Theme.strokeBase
            Behavior on color { ColorAnimation { duration: Theme.tFast } }

            Canvas {
                anchors.fill: parent
                visible: panel.schemeView
                property bool hot: flowMenu.opened || flowMouse.containsMouse
                onHotChanged: requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onVisibleChanged: if(visible) requestPaint()
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    ctx.clearRect(0, 0, width, height)
                    ctx.strokeStyle = hot ? Theme.brand : Theme.strokeBase
                    ctx.lineWidth = 2
                    ctx.setLineDash([4, 3])
                    var r = 6
                    var x = 1
                    var y = 1
                    var w = width - 2
                    var h = height - 2
                    ctx.beginPath()
                    ctx.moveTo(x + r, y)
                    ctx.lineTo(x + w - r, y)
                    ctx.quadraticCurveTo(x + w, y, x + w, y + r)
                    ctx.lineTo(x + w, y + h - r)
                    ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h)
                    ctx.lineTo(x + r, y + h)
                    ctx.quadraticCurveTo(x, y + h, x, y + h - r)
                    ctx.lineTo(x, y + r)
                    ctx.quadraticCurveTo(x, y, x + r, y)
                    ctx.closePath()
                    ctx.stroke()
                }
            }

            Row {
                id: flowRow
                anchors.centerIn: parent
                spacing: 8
                Text {
                    visible: !panel.schemeView
                    width: Math.min(200, implicitWidth)
                    elide: Text.ElideRight
                    text: studio.currentFlow >= 0 && studio.flows.length > studio.currentFlow ? studio.flows[studio.currentFlow].name : ""
                    color: Theme.fgStrong
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    font.weight: Font.Medium
                }
                Text {
                    visible: panel.schemeView
                    text: "（方案）"
                    color: Theme.fgFaint
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.Medium
                    font.letterSpacing: 0.5
                }
                AgvIcon {
                    width: 8
                    height: 8
                    y: (flowRow.height - height) / 2
                    name: "chevron-right"
                    rotation: 90
                    color: Theme.fgMuted
                }
            }
            MouseArea {
                id: flowMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: flowMenu.opened ? flowMenu.close() : flowMenu.open()
            }

            Popup {
                id: flowMenu
                x: 0
                y: flowSwitchBtn.height + 6
                width: 228
                padding: 6
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                background: Rectangle {
                    color: Theme.bgPanel
                    border.width: 2
                    border.color: Theme.strokeBase
                    radius: Theme.rLg
                }
                contentItem: Column {
                    spacing: 0
                    Repeater {
                        model: panel.flowOptions
                        Rectangle {
                            width: flowMenu.availableWidth
                            height: 34
                            radius: Theme.rMd
                            color: modelData.current === true ? Theme.bgSelected : (flowOptMouse.containsMouse ? Theme.bgHover : "transparent")
                            Text {
                                x: 9
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                                color: modelData.current === true ? Theme.brand : Theme.fgBase
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fsXs
                                font.weight: Font.Medium
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 9
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.meta
                                color: Theme.fgFaint
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fs2xs
                            }
                            MouseArea {
                                id: flowOptMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    studio.switchFlow(modelData.index)
                                    flowMenu.close()
                                }
                            }
                        }
                    }
                }
            }
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: panel.schemeView ? "SCHEME MODE" : "EDIT MODE"
            color: Theme.fgFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
            font.letterSpacing: 1.2
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
    }

    // ---------- 画布 ----------
    Item {
        id: stage
        anchors.top: caption.bottom
        anchors.bottom: foot.top
        width: parent.width
        clip: true

        Canvas {
            id: gridCanvas
            anchors.fill: parent
            enabled: false
            property bool showGrid: panel.gridVisible
            property bool darkMode: Theme.dark
            onShowGridChanged: requestPaint()
            onDarkModeChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.clearRect(0, 0, width, height)
                if(showGrid){
                    ctx.strokeStyle = darkMode ? "rgba(45,226,230,0.17)" : "rgba(14,124,134,0.20)"
                    ctx.lineWidth = 1
                    for(var x = 0; x <= width; x += 18){
                        ctx.beginPath()
                        ctx.moveTo(x + 0.5, 0)
                        ctx.lineTo(x + 0.5, height)
                        ctx.stroke()
                    }
                    for(var y = 0; y <= height; y += 18){
                        ctx.beginPath()
                        ctx.moveTo(0, y + 0.5)
                        ctx.lineTo(width, y + 0.5)
                        ctx.stroke()
                    }
                }
                var glow = ctx.createRadialGradient(width / 2, height * 0.45, 10, width / 2, height * 0.45, width * 0.55)
                glow.addColorStop(0, darkMode ? "rgba(45,226,230,0.05)" : "rgba(14,124,134,0.04)")
                glow.addColorStop(1, "rgba(0,0,0,0)")
                ctx.fillStyle = glow
                ctx.fillRect(0, 0, width, height)
            }
        }

        Flickable {
            id: flick
            anchors.fill: parent
            clip: true
            interactive: false
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: Math.max(width, zoomWrap.x + zoomWrap.width + 16)
            contentHeight: Math.max(height, zoomWrap.y + zoomWrap.height + 16)

            Item {
                id: zoomWrap
                width: panel.worldW * panel.zoom
                height: panel.worldH * panel.zoom
                x: 16 + Math.max(0, (flick.width - 32 - width) / 2)
                y: 16 + Math.max(0, (flick.height - 32 - height) / 2)

                Rectangle {
                    id: canvas
                    width: panel.worldW
                    height: panel.worldH
                    color: "transparent"
                    transform: Scale {
                        origin.x: 0
                        origin.y: 0
                        xScale: panel.zoom
                        yScale: panel.zoom
                    }

                    function moveNodeTo(id, x, y) {
                        panel.moveNodeTo(id, x, y)
                    }

                    MouseArea {
                        id: canvasClickArea
                        anchors.fill: parent
                        z: 0
                        cursorShape: Qt.ArrowCursor
                        onClicked: {
                            studio.clearSelection()
                            panel.canvasClicked()
                        }
                    }

                    Canvas {
                        id: wires
                        anchors.fill: parent
                        z: 1
                        enabled: false
                        property real phase: 0
                        onPhaseChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()

                        Connections {
                            target: nodeModel
                            function onDataChanged() { wires.requestPaint() }
                            function onCountChanged() { wires.requestPaint() }
                        }
                        NumberAnimation on phase {
                            from: 0
                            to: -15
                            duration: 700
                            loops: Animation.Infinite
                            running: panel.running
                        }
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.clearRect(0, 0, width, height)
                            function posOf(id) {
                                for(var i = 0; i < nodeModel.count; ++i){
                                    var n = nodeModel.get(i)
                                    if(n.id === id)
                                        return n
                                }
                                return null
                            }
                            for(var e = 0; e < panel.edgeList.length; ++e){
                                var edge = panel.edgeList[e]
                                var a = posOf(edge.from)
                                var b = posOf(edge.to)
                                if(a === null || b === null)
                                    continue
                                var x1 = a.x + Theme.nodeWidth
                                var y1 = a.y + Theme.nodeHeight / 2
                                var x2 = b.x
                                var y2 = b.y + Theme.nodeHeight / 2
                                var c = Math.max(26, (x2 - x1) / 2)
                                var color = edge.hot ? Theme.danger : Theme.brand

                                ctx.beginPath()
                                ctx.moveTo(x1, y1)
                                ctx.bezierCurveTo(x1 + c, y1, x2 - c, y2, x2, y2)
                                ctx.strokeStyle = edge.hot ? "rgba(255,92,71,0.12)" : (Theme.dark ? "rgba(45,226,230,0.12)" : "rgba(14,124,134,0.10)")
                                ctx.lineWidth = 9
                                ctx.setLineDash([])
                                ctx.stroke()

                                ctx.beginPath()
                                ctx.moveTo(x1, y1)
                                ctx.bezierCurveTo(x1 + c, y1, x2 - c, y2, x2, y2)
                                ctx.strokeStyle = color
                                ctx.lineWidth = 3
                                ctx.lineCap = "round"
                                if(edge.hot)
                                    ctx.setLineDash([6, 4])
                                else if(panel.running)
                                    ctx.setLineDash([9, 6])
                                else
                                    ctx.setLineDash([])
                                ctx.lineDashOffset = phase
                                ctx.stroke()
                                ctx.setLineDash([])

                                ctx.fillStyle = color
                                ctx.beginPath()
                                ctx.moveTo(x2 - 7, y2 - 3.5)
                                ctx.lineTo(x2, y2)
                                ctx.lineTo(x2 - 7, y2 + 3.5)
                                ctx.closePath()
                                ctx.fill()
                            }
                        }
                    }

                    Repeater {
                        model: nodeModel
                        delegate: FlowNode {
                            x: model.x
                            y: model.y
                            nodeId: model.id
                            nodeType: model.type
                            nodeName: model.name
                            nodeSub: model.sub
                            selected: model.id === panel.selectedId
                            panMode: panel.panMode
                            worldWidth: panel.worldW
                            worldHeight: panel.worldH
                            canvasItem: canvas
                            focus: model.id === panel.selectedId
                            onSelectRequested: function(id) {
                                studio.selectNode(id)
                            }
                            onMoved: function(id, nx, ny) { studio.moveNode(id, nx, ny) }
                        }
                    }
                }
            }
        }

        // 方案视图：清空画布后的空状态
        Item {
            id: emptyState
            anchors.fill: parent
            visible: panel.schemeView
            z: 5

            Column {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 320)
                spacing: 12

                Item {
                    width: 58
                    height: 58
                    anchors.horizontalCenter: parent.horizontalCenter

                    Rectangle {
                        anchors.fill: parent
                        radius: 13
                        color: Theme.bgSubtle
                        z: -1
                    }
                    Canvas {
                        anchors.fill: parent
                        property bool darkMode: Theme.dark
                        onDarkModeChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.clearRect(0, 0, width, height)
                            ctx.strokeStyle = Theme.strokeStrong
                            ctx.lineWidth = 2
                            ctx.setLineDash([5, 4])
                            var r = 14
                            var x = 1
                            var y = 1
                            var w = width - 2
                            var h = height - 2
                            ctx.beginPath()
                            ctx.moveTo(x + r, y)
                            ctx.lineTo(x + w - r, y)
                            ctx.quadraticCurveTo(x + w, y, x + w, y + r)
                            ctx.lineTo(x + w, y + h - r)
                            ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h)
                            ctx.lineTo(x + r, y + h)
                            ctx.quadraticCurveTo(x, y + h, x, y + h - r)
                            ctx.lineTo(x, y + r)
                            ctx.quadraticCurveTo(x, y, x + r, y)
                            ctx.closePath()
                            ctx.stroke()
                        }
                    }
                    AgvIcon {
                        anchors.centerIn: parent
                        width: 27
                        height: 27
                        name: "layers"
                        color: Theme.brand
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "方案视图"
                    color: Theme.fgBase
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsMd
                    font.weight: Font.Bold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: "当前展示方案级属性。请从流程列表选择具体流程，进入流程画板编辑工具对象。"
                    color: Theme.fgFaint
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    lineHeight: 1.7
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "SCHEME LEVEL · NO FLOW SELECTED"
                    color: Theme.brandInk
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.8
                }
            }
        }

        // 平移：按住左键拖动视角
        MouseArea {
            id: panArea
            anchors.fill: parent
            visible: panel.panMode
            enabled: panel.panMode
            acceptedButtons: Qt.LeftButton
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            z: 20
            property real pressX: 0
            property real pressY: 0
            property real startX: 0
            property real startY: 0
            onPressed: function(m) {
                pressX = m.x
                pressY = m.y
                startX = flick.contentX
                startY = flick.contentY
            }
            onPositionChanged: function(m) {
                if(!pressed)
                    return
                var maxX = Math.max(0, flick.contentWidth - flick.width)
                var maxY = Math.max(0, flick.contentHeight - flick.height)
                flick.contentX = Math.max(0, Math.min(maxX, startX - (m.x - pressX)))
                flick.contentY = Math.max(0, Math.min(maxY, startY - (m.y - pressY)))
            }
        }

        // 固定取景框：边框 + 四角
        Canvas {
            id: frameCanvas
            anchors.fill: parent
            z: 30
            enabled: false
            property bool darkMode: Theme.dark
            onDarkModeChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.clearRect(0, 0, width, height)
                var inset = 16
                var radius = 10
                var x = inset + 1
                var y = inset + 1
                var w = width - inset * 2 - 2
                var h = height - inset * 2 - 2
                ctx.strokeStyle = Theme.strokeStrong
                ctx.lineWidth = 2
                ctx.beginPath()
                ctx.moveTo(x + radius, y)
                ctx.lineTo(x + w - radius, y)
                ctx.quadraticCurveTo(x + w, y, x + w, y + radius)
                ctx.lineTo(x + w, y + h - radius)
                ctx.quadraticCurveTo(x + w, y + h, x + w - radius, y + h)
                ctx.lineTo(x + radius, y + h)
                ctx.quadraticCurveTo(x, y + h, x, y + h - radius)
                ctx.lineTo(x, y + radius)
                ctx.quadraticCurveTo(x, y, x + radius, y)
                ctx.closePath()
                ctx.stroke()

                var c = inset + 8
                var l = 18
                ctx.strokeStyle = Theme.brand
                ctx.lineWidth = 3
                ctx.globalAlpha = 0.75
                ctx.beginPath()
                ctx.moveTo(c, c + l)
                ctx.lineTo(c, c)
                ctx.lineTo(c + l, c)
                ctx.moveTo(width - c - l, c)
                ctx.lineTo(width - c, c)
                ctx.lineTo(width - c, c + l)
                ctx.moveTo(c, height - c - l)
                ctx.lineTo(c, height - c)
                ctx.lineTo(c + l, height - c)
                ctx.moveTo(width - c - l, height - c)
                ctx.lineTo(width - c, height - c)
                ctx.lineTo(width - c, height - c - l)
                ctx.stroke()
                ctx.globalAlpha = 1
            }
        }

        WheelHandler {
            onWheel: function(event) {
                panel.setZoom(panel.zoom + (event.angleDelta.y > 0 ? 0.1 : -0.1))
            }
        }
    }

    // ---------- 底部图例 ----------
    Rectangle {
        id: foot
        anchors.bottom: parent.bottom
        width: parent.width
        height: 32
        color: Theme.bgSubtle
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
        Row {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            spacing: 20
            Item {
                width: legend1.width + 22
                height: 16
                Rectangle { width: 16; height: 2; y: 7; radius: 1; color: Theme.brand }
                Text { id: legend1; x: 22; text: "数据流"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
            }
            Item {
                width: legend2.width + 22
                height: 16
                Rectangle { width: 16; height: 2; y: 7; radius: 1; color: Theme.danger }
                Text { id: legend2; x: 22; text: "异常分支"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
            }
            Text {
                text: "滚轮缩放 · 平移拖视角 · 拖动节点重排 · 点击节点编辑参数"
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }
}
