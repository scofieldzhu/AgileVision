import QtQuick
import AgvUiKit 1.0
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
    property string selectedEdge: studio.selectedEdge
    property var edgeList: studio.edges
    property bool connecting: false
    property string connectFromNode: ""
    property string connectFromPin: ""
    property point connectToPoint: Qt.point(0, 0)
    property string connectHoverNode: ""
    property string connectHoverPin: ""
    property string selectedPinNode: ""
    property string selectedPinDir: ""
    property string selectedPinKey: ""
    property var pinHint: null
    property real hintX: 0
    property real hintY: 0
    readonly property bool schemeView: studio.currentFlow < 0
    readonly property bool flowLocked: studio.runMode !== "Ready"
    readonly property var flowOptions: {
        var options = []
        var list = studio.flows
        for(var i = 0; i < list.length; ++i){
            options.push({
                index: list[i].index,
                name: list[i].name,
                meta: list[i].nodeCount + qsTr(" Node"),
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
        refreshPinHint()
        wires.requestPaint()
    }

    function moveNodeTo(id, x, y) {
        for(var i = 0; i < nodeModel.count; ++i){
            if(nodeModel.get(i).id === id){
                nodeModel.setProperty(i, "x", x)
                nodeModel.setProperty(i, "y", y)
                refreshPinHint()
                wires.requestPaint()
                return
            }
        }
    }

    function nodeById(id) {
        for(var i = 0; i < nodeModel.count; ++i){
            if(nodeModel.get(i).id === id)
                return nodeModel.get(i)
        }
        return null
    }

    function nodeHeightFor(type) {
        var counts = {
            capture: [0, 1], locate: [1, 1], measure: [1, 1], defect: [1, 1],
            ocr: [1, 1], logic: [3, 1], output: [2, 0]
        }
        var pair = counts[type] !== undefined ? counts[type] : [1, 1]
        return Theme.pinNodeHeight(Math.max(1, Math.max(pair[0], pair[1])))
    }

    function pinsOf(node, dir) {
        if(node === null || node === undefined)
            return []
        var raw = dir === "in" ? node.inputsJson : node.outputsJson
        if(raw === undefined || raw === null || raw.length === 0)
            return []
        try {
            return JSON.parse(raw)
        } catch(e) {
            return []
        }
    }

    function pinPoint(node, key, dir) {
        if(node === null)
            return null
        var list = pinsOf(node, dir)
        for(var i = 0; i < list.length; ++i){
            if(list[i].key === key){
                return {
                    x: dir === "in" ? node.x + 1 : node.x + Theme.nodeWidth - 1,
                    y: node.y + Theme.nodeHeaderHeight + Theme.nodePinPad +
                       i * Theme.nodePinRowHeight + Theme.nodePinRowHeight / 2
                }
            }
        }
        return null
    }

    function pinInfo(nodeId, dir, key) {
        var n = nodeById(nodeId)
        if(n === null)
            return null
        var list = pinsOf(n, dir)
        for(var i = 0; i < list.length; ++i){
            if(list[i].key === key){
                return {
                    nodeId: nodeId, dir: dir, key: key,
                    name: list[i].name, dataType: list[i].dataType || "Unknown",
                    linked: !!list[i].linked, point: pinPoint(n, key, dir)
                }
            }
        }
        return null
    }

    function panelPointOf(wx, wy) {
        return canvas.mapToItem(panel, wx, wy)
    }

    function selectPin(nodeId, dir, key) {
        selectedPinNode = nodeId
        selectedPinDir = dir
        selectedPinKey = key
        refreshPinHint()
    }

    function clearSelectedPin() {
        selectedPinNode = ""
        selectedPinDir = ""
        selectedPinKey = ""
        refreshPinHint()
    }

    // 选中引脚时显示其数据类型；连线过程中改为显示源/目标类型与兼容性，便于判断能否建立连接。
    function refreshPinHint() {
        if(schemeView || panMode){
            pinHint = null
            return
        }
        var target = null
        var source = null
        if(connecting && connectHoverNode !== "" && connectHoverPin !== ""){
            target = pinInfo(connectHoverNode, "in", connectHoverPin)
            source = pinInfo(connectFromNode, "out", connectFromPin)
        }else if(selectedPinNode !== "" && selectedPinKey !== ""){
            target = pinInfo(selectedPinNode, selectedPinDir, selectedPinKey)
        }
        if(target === null || target.point === null){
            pinHint = null
            return
        }
        var boxW = source !== null ? 236 : 196
        var boxH = source !== null ? 90 : 74
        var pt = panelPointOf(target.point.x, target.point.y)
        var hx = target.dir === "out" ? pt.x + 16 : pt.x - boxW - 16
        if(hx < 8)
            hx = pt.x + 16
        if(hx + boxW > panel.width - 8)
            hx = pt.x - boxW - 16
        hintX = Math.max(8, Math.min(panel.width - boxW - 8, hx))
        hintY = Math.max(8, Math.min(panel.height - 32 - boxH - 8, pt.y - boxH / 2))
        pinHint = {
            target: target,
            source: source,
            compatible: source !== null && source.dataType === target.dataType
        }
    }

    function inputPinAt(wx, wy, exceptNode) {
        var best = null
        var bestDistance = 11
        for(var i = 0; i < nodeModel.count; ++i){
            var n = nodeModel.get(i)
            if(n.id === exceptNode)
                continue
            var inputs = pinsOf(n, "in")
            for(var p = 0; p < inputs.length; ++p){
                var pt = pinPoint(n, inputs[p].key, "in")
                if(pt === null)
                    continue
                var d = Math.sqrt((pt.x - wx) * (pt.x - wx) + (pt.y - wy) * (pt.y - wy))
                if(d < bestDistance){
                    bestDistance = d
                    best = { node: n.id, pin: inputs[p].key }
                }
            }
        }
        return best
    }

    function beginConnect(nodeId, pinKey, sceneX, sceneY) {
        if(schemeView || panMode)
            return
        var world = canvas.mapFromItem(null, sceneX, sceneY)
        connecting = true
        connectFromNode = nodeId
        connectFromPin = pinKey
        connectToPoint = Qt.point(world.x, world.y)
        connectHoverNode = ""
        connectHoverPin = ""
        refreshPinHint()
        wires.requestPaint()
    }

    function updateConnect(sceneX, sceneY) {
        if(!connecting)
            return
        var world = canvas.mapFromItem(null, sceneX, sceneY)
        connectToPoint = Qt.point(world.x, world.y)
        var hit = inputPinAt(world.x, world.y, connectFromNode)
        connectHoverNode = hit !== null ? hit.node : ""
        connectHoverPin = hit !== null ? hit.pin : ""
        refreshPinHint()
        wires.requestPaint()
    }

    function finishConnect() {
        if(!connecting)
            return
        var fromNode = connectFromNode
        var fromPin = connectFromPin
        var toNode = connectHoverNode
        var toPin = connectHoverPin
        connecting = false
        connectFromNode = ""
        connectFromPin = ""
        connectHoverNode = ""
        connectHoverPin = ""
        refreshPinHint()
        if(!fromNode.length || !fromPin.length || !toNode.length || !toPin.length){
            wires.requestPaint()
            return
        }
        studio.connectPins(fromNode, fromPin, toNode, toPin)
        wires.requestPaint()
    }

    function cancelConnect() {
        connecting = false
        connectFromNode = ""
        connectFromPin = ""
        connectHoverNode = ""
        connectHoverPin = ""
        refreshPinHint()
        wires.requestPaint()
    }

    function edgeDistance(edge, wx, wy) {
        var a = nodeById(edge.from)
        var b = nodeById(edge.to)
        if(a === null || b === null)
            return -1
        var p1 = pinPoint(a, edge.fromPin, "out")
        var p2 = pinPoint(b, edge.toPin, "in")
        if(p1 === null || p2 === null)
            return -1
        var x1 = p1.x, y1 = p1.y, x2 = p2.x, y2 = p2.y
        var c = Math.max(24, (x2 - x1) / 2)
        var best = 1e9
        var prevX = x1, prevY = y1
        for(var i = 1; i <= 28; ++i){
            var t = i / 28
            var mt = 1 - t
            var px = mt * mt * mt * x1 + 3 * mt * mt * t * (x1 + c) +
                3 * mt * t * t * (x2 - c) + t * t * t * x2
            var py = mt * mt * mt * y1 + 3 * mt * mt * t * y1 +
                3 * mt * t * t * y2 + t * t * t * y2
            var dx = px - prevX
            var dy = py - prevY
            var len2 = dx * dx + dy * dy
            var u = len2 > 0 ? ((wx - prevX) * dx + (wy - prevY) * dy) / len2 : 0
            u = Math.max(0, Math.min(1, u))
            var qx = prevX + u * dx
            var qy = prevY + u * dy
            var d = Math.sqrt((wx - qx) * (wx - qx) + (wy - qy) * (wy - qy))
            if(d < best)
                best = d
            prevX = px
            prevY = py
        }
        return best
    }

    function edgeAt(wx, wy) {
        var bestId = ""
        var best = 8
        for(var i = 0; i < edgeList.length; ++i){
            var d = edgeDistance(edgeList[i], wx, wy)
            if(d >= 0 && d < best){
                best = d
                bestId = edgeList[i].id
            }
        }
        return bestId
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
        var h = nodeHeightFor(info.type)
        var x = Math.max(0, Math.min(worldW - Theme.nodeWidth, p.x - Theme.nodeWidth / 2))
        var y = Math.max(0, Math.min(worldH - h, p.y - h / 2))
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
        var cols = Math.max(2, Math.min(6, Math.floor((worldW - 32 + 44) / (Theme.nodeWidth + 44))))
        studio.autoLayout(cols)
    }
    function fitCanvas() {
        var z = Math.min((stage.width - 32) / Theme.canvasWidth, (stage.height - 32) / Theme.canvasHeight, 1.6)
        setZoom(Math.max(0.4, z))
        flick.contentX = 0
        flick.contentY = 0
        studio.notify(qsTr("Canvas fitted to window ") + Math.round(panel.zoom * 100) + "%")
    }
    function setPanMode(on) {
        panel.panMode = on
        studio.notify(on ? qsTr("Pan mode: drag with left button") : qsTr("Pan exited, node editing restored"))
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
        function onEdgesChanged() { wires.requestPaint() }
        function onSelectedEdgeChanged() { wires.requestPaint() }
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

            ChipButton { text: qsTr("New Process"); onClicked: studio.createFlow() }
            ChipButton { text: qsTr("Delete Process"); danger: true; onClicked: studio.deleteFlow() }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: qsTr("Auto Arrange")
                onClicked: {
                    if(nodeModel.count === 0)
                        studio.notify(qsTr("No tools to arrange"))
                    else
                        panel.autoLayout()
                }
            }
            ChipButton {
                text: qsTr("Grid")
                active: panel.gridVisible
                onClicked: panel.gridVisible = !panel.gridVisible
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton { text: qsTr("Delete Node"); danger: true; onClicked: studio.deleteSelected() }
            ChipButton { text: qsTr("Delete Connection"); danger: true; onClicked: studio.deleteSelectedEdge() }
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
            ChipButton { text: qsTr("Fit"); onClicked: panel.fitCanvas() }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: qsTr("Pan")
                iconName: "pan"
                active: panel.panMode
                onClicked: panel.setPanMode(!panel.panMode)
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: panel.fullscreen ? qsTr("Exit Fullscreen") : qsTr("Fullscreen")
                onClicked: panel.fullscreenToggled()
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: qsTr("Auto Collapse")
                active: panel.autoFold
                onClicked: panel.autoFold = !panel.autoFold
            }
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: nodeModel.count + qsTr(" Node · ") + panel.edgeList.length + qsTr(" Connection")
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
            opacity: panel.flowLocked ? 0.5 : 1.0
            color: flowMenu.opened ? Theme.bgSelected : Theme.bgPanel
            border.width: panel.schemeView ? 0 : 2
            border.color: panel.flowLocked ? Theme.strokeBase : (flowMenu.opened || flowMouse.containsMouse ? Theme.brand : Theme.strokeBase)
            Behavior on color { ColorAnimation { duration: Theme.tFast } }
            Behavior on opacity { NumberAnimation { duration: Theme.tFast } }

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
                    text: qsTr("(Scheme)")
                    color: Theme.fgFaint
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.Medium
                    font.letterSpacing: 0.5
                }
                AgvIcon {
                    width: 10
                    height: 10
                    y: (flowRow.height - height) / 2
                    name: panel.flowLocked ? "lock" : "chevron-right"
                    rotation: panel.flowLocked ? 0 : 90
                    color: panel.flowLocked ? Theme.fgFaint : Theme.fgMuted
                }
            }
            MouseArea {
                id: flowMouse
                anchors.fill: parent
                hoverEnabled: true
                enabled: !panel.flowLocked
                cursorShape: panel.flowLocked ? Qt.ForbiddenCursor : Qt.PointingHandCursor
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
                        onClicked: function(m) {
                            var edgeId = panel.edgeAt(m.x, m.y)
                            if(edgeId !== ""){
                                studio.selectEdge(edgeId)
                                return
                            }
                            studio.clearSelection()
                            panel.clearSelectedPin()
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

                            function drawEdge(edge) {
                                var a = panel.nodeById(edge.from)
                                var b = panel.nodeById(edge.to)
                                if(a === null || b === null)
                                    return
                                var p1 = panel.pinPoint(a, edge.fromPin, "out")
                                var p2 = panel.pinPoint(b, edge.toPin, "in")
                                if(p1 === null || p2 === null)
                                    return
                                var x1 = p1.x, y1 = p1.y, x2 = p2.x, y2 = p2.y
                                var c = Math.max(24, (x2 - x1) / 2)
                                var selected = edge.id === panel.selectedEdge
                                var color = selected ? Theme.warning : (edge.hot ? Theme.danger : Theme.brand)
                                ctx.save()
                                if(!selected){
                                    ctx.beginPath()
                                    ctx.moveTo(x1, y1)
                                    ctx.bezierCurveTo(x1 + c, y1, x2 - c, y2, x2, y2)
                                    ctx.strokeStyle = edge.hot ? "rgba(255,92,71,0.12)" :
                                        (Theme.dark ? "rgba(45,226,230,0.12)" : "rgba(14,124,134,0.10)")
                                    ctx.lineWidth = 9
                                    ctx.setLineDash([])
                                    ctx.stroke()
                                }
                                ctx.beginPath()
                                ctx.moveTo(x1, y1)
                                ctx.bezierCurveTo(x1 + c, y1, x2 - c, y2, x2, y2)
                                ctx.strokeStyle = color
                                ctx.lineWidth = selected ? 4 : 2.5
                                ctx.lineCap = "round"
                                if(selected)
                                    ctx.setLineDash([])
                                else if(edge.hot)
                                    ctx.setLineDash([6, 4])
                                else if(panel.running)
                                    ctx.setLineDash([9, 6])
                                else
                                    ctx.setLineDash([])
                                ctx.lineDashOffset = (panel.running && !edge.hot && !selected) ? panel.phase : 0
                                ctx.stroke()
                                ctx.setLineDash([])

                                ctx.fillStyle = color
                                ctx.beginPath()
                                ctx.moveTo(x2 - 7, y2 - 3.5)
                                ctx.lineTo(x2, y2)
                                ctx.lineTo(x2 - 7, y2 + 3.5)
                                ctx.closePath()
                                ctx.fill()
                                ctx.restore()
                            }

                            for(var pass = 0; pass < 2; ++pass){
                                for(var e = 0; e < panel.edgeList.length; ++e){
                                    var edge = panel.edgeList[e]
                                    var isSelected = edge.id === panel.selectedEdge
                                    if((pass === 1) !== isSelected)
                                        continue
                                    drawEdge(edge)
                                }
                            }

                            if(panel.connecting){
                                var fromNode = panel.nodeById(panel.connectFromNode)
                                var p1 = panel.pinPoint(fromNode, panel.connectFromPin, "out")
                                if(p1 !== null){
                                    var end = panel.connectToPoint
                                    if(panel.connectHoverNode !== ""){
                                        var hoverNode = panel.nodeById(panel.connectHoverNode)
                                        var snapped = panel.pinPoint(hoverNode, panel.connectHoverPin, "in")
                                        if(snapped !== null)
                                            end = snapped
                                    }
                                    var c2 = Math.max(24, (end.x - p1.x) / 2)
                                    ctx.beginPath()
                                    ctx.moveTo(p1.x, p1.y)
                                    ctx.bezierCurveTo(p1.x + c2, p1.y, end.x - c2, end.y, end.x, end.y)
                                    ctx.strokeStyle = Theme.warning
                                    ctx.lineWidth = 2
                                    ctx.setLineDash([6, 4])
                                    ctx.stroke()
                                    ctx.setLineDash([])
                                    ctx.fillStyle = Theme.warning
                                    ctx.beginPath()
                                    ctx.arc(end.x, end.y, 3, 0, Math.PI * 2)
                                    ctx.fill()
                                }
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
                            nodeName: qsTr(model.name)
                            nodeSub: model.sub
                            selected: model.id === panel.selectedId
                            panMode: panel.panMode
                            inputs: panel.pinsOf(model, "in")
                            outputs: panel.pinsOf(model, "out")
                            connectHoverNode: panel.connectHoverNode
                            connectHoverPin: panel.connectHoverPin
                            selectedPinDir: panel.selectedPinNode === model.id ? panel.selectedPinDir : ""
                            selectedPinKey: panel.selectedPinNode === model.id ? panel.selectedPinKey : ""
                            worldWidth: panel.worldW
                            worldHeight: panel.worldH
                            canvasItem: canvas
                            focus: model.id === panel.selectedId
                            onSelectRequested: function(id) {
                                studio.selectNode(id)
                            }
                            onMoved: function(id, nx, ny) { studio.moveNode(id, nx, ny) }
                            onConnectStarted: function(id, pinKey, sx, sy) { panel.beginConnect(id, pinKey, sx, sy) }
                            onConnectMoved: function(sx, sy) { panel.updateConnect(sx, sy) }
                            onConnectFinished: panel.finishConnect()
                            onConnectCanceled: panel.cancelConnect()
                            onPinSelected: function(id, dir, key) { panel.selectPin(id, dir, key) }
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
                    text: qsTr("Scheme View")
                    color: Theme.fgBase
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsMd
                    font.weight: Font.Bold
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: qsTr("Showing scheme properties. Select a process to edit its tools.")
                    color: Theme.fgFaint
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    lineHeight: 1.7
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("SCHEME LEVEL · NO FLOW SELECTED")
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

    // ---------- 引脚类型提示：选中 SinkPin / SourcePin 显示数据类型 ----------
    Component {
        id: pinTipContent
        Column {
            x: 12
            y: 9
            spacing: 5
            Row {
                spacing: 6
                Rectangle {
                    width: 58
                    height: 16
                    radius: 3
                    color: Theme.selectionTint
                    Text {
                        anchors.centerIn: parent
                        text: panel.pinHint.target.dir === "in" ? qsTr("SinkPin") : qsTr("SourcePin")
                        color: Theme.selection
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                        font.weight: Font.Bold
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 100
                    text: panel.pinHint.target.name
                    color: Theme.fgStrong
                    font.family: Theme.fontMono
                    font.pixelSize: 11
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
            }
            Row {
                spacing: 6
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Type")
                    color: Theme.fgMuted
                    font.family: Theme.fontMono
                    font.pixelSize: 10
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: panel.pinHint.target.dataType
                    color: Theme.brand
                    font.family: Theme.fontMono
                    font.pixelSize: 11
                    font.weight: Font.Bold
                }
            }
            Row {
                visible: panel.pinHint.source !== null
                spacing: 6
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: panel.pinHint.source !== null ? qsTr("From") + " " + panel.pinHint.source.dataType : ""
                    color: Theme.fgMuted
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: panel.pinHint.compatible ? qsTr("Compatible") : qsTr("Type mismatch")
                    color: panel.pinHint.compatible ? Theme.success : Theme.danger
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.weight: Font.Bold
                }
            }
            Text {
                visible: panel.pinHint.source === null
                text: qsTr("Match data type to connect")
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: 9
            }
        }
    }

    Rectangle {
        id: pinTip
        visible: panel.pinHint !== null
        enabled: false
        z: 30
        x: panel.hintX
        y: panel.hintY
        width: panel.pinHint !== null && panel.pinHint.source !== null ? 236 : 196
        height: panel.pinHint !== null && panel.pinHint.source !== null ? 90 : 74
        radius: 8
        color: Theme.bgPanel
        border.width: 1
        border.color: Theme.strokeStrong

        Rectangle {
            anchors.fill: parent
            anchors.topMargin: 3
            radius: 8
            color: "#000000"
            opacity: 0.22
            z: -1
        }

        Loader {
            active: panel.pinHint !== null
            sourceComponent: pinTipContent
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
                Text { id: legend1; x: 22; text: qsTr("Data Flow"); color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
            }
            Item {
                width: legend2.width + 22
                height: 16
                Rectangle { width: 16; height: 2; y: 7; radius: 1; color: Theme.danger }
                Text { id: legend2; x: 22; text: qsTr("Exception Branch"); color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
            }
            Text {
                text: qsTr("Drag from output pin to input pin · single input connection · fan-out allowed")
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }
}
