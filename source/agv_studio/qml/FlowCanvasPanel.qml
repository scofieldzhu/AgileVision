import QtQuick

// 流程画布：工具栏 / 阶段条 / 带网格的 760×340 取景 / 贝塞尔连线 / 可拖拽节点。
Rectangle {
    id: panel
    property bool running: false
    property bool gridVisible: true
    property bool autoFold: false
    property string selectedId: studio.selectedId
    property var edgeList: studio.edges
    signal nodeSelected()
    signal canvasClicked()
    signal toolsShouldCollapse()
    signal propsShouldExpand()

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

    Component.onCompleted: rebuildNodes()
    Connections {
        target: studio
        function onNodesChanged() { panel.rebuildNodes() }
    }

    ListModel { id: nodeModel }

    // ---------- 工具栏 ----------
    Item {
        id: toolbar
        width: parent.width
        height: 44

        Row {
            x: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            ChipButton {
                text: "自动排列"
                onClicked: studio.autoLayout()
            }
            ChipButton {
                text: "网格"
                active: panel.gridVisible
                onClicked: {
                    panel.gridVisible = !panel.gridVisible
                    gridCanvas.requestPaint()
                }
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: "删除节点"
                danger: true
                onClicked: studio.deleteSelected()
            }
            Rectangle { width: 2; height: 16; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
            ChipButton {
                text: "适应"
                onClicked: studio.notify("画布已适应窗口")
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

    // ---------- 阶段条 ----------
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
                text: "PROCESS FLOW"
                color: Theme.fgOnPrimary
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
                font.weight: Font.Bold
                font.letterSpacing: 1.6
            }
        }
        Text {
            anchors.left: stageBadge.right
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: "连接器检测 · v1.2"
            color: Theme.fgMuted
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsXs
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "EDIT MODE"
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

    // ---------- 取景区 ----------
    Flickable {
        id: flowScroll
        anchors.top: caption.bottom
        anchors.bottom: foot.top
        width: parent.width
        contentWidth: Math.max(width, Theme.canvasWidth + 16)
        contentHeight: Math.max(height, Theme.canvasHeight + 16)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width || contentHeight > height

        Item {
            id: canvasHost
            width: flowScroll.contentWidth
            height: flowScroll.contentHeight

            Rectangle {
                id: canvas
                width: Theme.canvasWidth
                height: Theme.canvasHeight
                x: (canvasHost.width - width) / 2
                y: (canvasHost.height - height) / 2
                color: Theme.bgCanvas
                border.width: 2
                border.color: Theme.strokeStrong
                radius: Theme.rLg
                clip: false

                function moveNodeTo(id, x, y) {
                    panel.moveNodeTo(id, x, y)
                }

                Canvas {
                    id: gridCanvas
                    anchors.fill: parent
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    property bool grid: panel.gridVisible
                    onGridChanged: requestPaint()
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        ctx.clearRect(0, 0, width, height)
                        if(grid){
                            ctx.strokeStyle = Theme.dark ? "rgba(45,226,230,0.045)" : "rgba(14,124,134,0.07)"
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
                        glow.addColorStop(0, Theme.dark ? "rgba(45,226,230,0.05)" : "rgba(14,124,134,0.04)")
                        glow.addColorStop(1, "rgba(0,0,0,0)")
                        ctx.fillStyle = glow
                        ctx.fillRect(0, 0, width, height)
                    }
                }

                MouseArea {
                    id: canvasClickArea
                    anchors.fill: parent
                    onClicked: panel.canvasClicked()
                }

                Canvas {
                    id: wires
                    anchors.fill: parent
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

                            // 先画一层宽而淡的光晕，模拟设计稿的 drop-shadow。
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
                        hasError: model.error
                        canvasItem: canvas
                        focus: model.id === panel.selectedId
                        onSelectRequested: function(id) {
                            studio.selectNode(id)
                            panel.nodeSelected()
                        }
                        onMoved: function(id, nx, ny) { studio.moveNode(id, nx, ny) }
                        onHoveredChanged: {
                            if(hovered)
                                wires.requestPaint()
                        }
                    }
                }

                // 四角取景框
                Canvas {
                    anchors.fill: parent
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        ctx.clearRect(0, 0, width, height)
                        ctx.strokeStyle = Theme.brand
                        ctx.lineWidth = 3
                        ctx.globalAlpha = 0.75
                        var m = 8
                        var l = 18
                        ctx.beginPath()
                        ctx.moveTo(m, m + l)
                        ctx.lineTo(m, m)
                        ctx.lineTo(m + l, m)
                        ctx.moveTo(width - m - l, m)
                        ctx.lineTo(width - m, m)
                        ctx.lineTo(width - m, m + l)
                        ctx.moveTo(m, height - m - l)
                        ctx.lineTo(m, height - m)
                        ctx.lineTo(m + l, height - m)
                        ctx.moveTo(width - m - l, height - m)
                        ctx.lineTo(width - m, height - m)
                        ctx.lineTo(width - m, height - m - l)
                        ctx.stroke()
                        ctx.globalAlpha = 1
                    }
                }

                DropArea {
                    anchors.fill: parent
                    onDropped: function(drop) {
                        var raw = drop.getDataAsString("application/x-agv-tool")
                        if(!raw)
                            return
                        var info = JSON.parse(raw)
                        panel.addTool(info.type, info.name, info.prefix, drop.x - Theme.nodeWidth / 2, drop.y - Theme.nodeHeight / 2)
                    }
                }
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
                text: "拖动节点重排 · 点击节点编辑参数"
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
    }
}
