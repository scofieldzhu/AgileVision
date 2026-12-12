import QtQuick
import AgvUiKit 1.0

// 工具箱：分组工具库 + 搜索 + 拖拽入画布。
PanelFrame {
    id: panel
    title: qsTr("Toolbox")
    sideText: qsTr("Drag to canvas")
    property string searchText: ""
    property bool dragActive: false
    signal addRequested(string type, string name, string prefix, int x, int y)
    signal toolDragStarted(string type, string name, string prefix, real sceneX, real sceneY)
    signal toolDragMoved(real sceneX, real sceneY)
    signal toolDragFinished(real sceneX, real sceneY)
    signal toolDragCanceled()

    readonly property var fallbackLibrary: [
        { group: qsTr("Capture"), type: "capture", name: qsTr("Image Capture"), prefix: "CAPTURE" },
        { group: qsTr("Locate & Match"), type: "locate", name: qsTr("Template Matching"), prefix: "LOCATE" },
        { group: qsTr("Locate & Match"), type: "locate", name: qsTr("Feature Locate"), prefix: "FEATURE" },
        { group: qsTr("Detection & Measurement"), type: "measure", name: qsTr("Dimension Measurement"), prefix: "MEASURE" },
        { group: qsTr("Detection & Measurement"), type: "defect", name: qsTr("Defect Detection"), prefix: "DEFECT" },
        { group: qsTr("Detection & Measurement"), type: "ocr", name: qsTr("Character Recognition"), prefix: "OCR" },
        { group: qsTr("Logic & Output"), type: "logic", name: qsTr("Logic Judgment"), prefix: "LOGIC" },
        { group: qsTr("Logic & Output"), type: "output", name: qsTr("Result Output"), prefix: "OUTPUT" }
    ]

    // 工具箱数据来自 agv_toolbox 的 GUI 插件（tool.json）；插件缺失时回退内置示例。
    readonly property var library: studio.toolbox.length > 0 ? studio.toolbox : fallbackLibrary

    readonly property var visibleGroups: {
        var query = panel.searchText.trim().toLowerCase()
        var groups = []
        for(var i = 0; i < panel.library.length; ++i){
            var entry = panel.library[i]
            if(query.length > 0 && entry.name.toLowerCase().indexOf(query) < 0)
                continue
            var group = null
            for(var j = 0; j < groups.length; ++j){
                if(groups[j].title === entry.group)
                    group = groups[j]
            }
            if(group === null){
                group = { title: entry.group, items: [] }
                groups.push(group)
            }
            group.items.push(entry)
        }
        return groups
    }

    readonly property int visibleCount: {
        var n = 0
        for(var i = 0; i < panel.visibleGroups.length; ++i)
            n += panel.visibleGroups[i].items.length
        return n
    }

    Rectangle {
        id: searchBar
        anchors.top: parent.top
        width: parent.width
        height: 54
        color: "transparent"
        border.width: 0
        StyledField {
            id: searchField
            x: 10
            y: 10
            width: parent.width - 20
            height: 34
            leftPadding: 30
            placeholder: qsTr("Search tools")
            onTextEdited: panel.searchText = text
        }
        AgvIcon {
            x: 21
            y: 20
            width: 13
            height: 13
            name: "search"
            color: Theme.fgMuted
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
    }

    Flickable {
        id: flick
        anchors.top: searchBar.bottom
        anchors.bottom: foot.top
        width: parent.width
        contentWidth: width
        contentHeight: listColumn.height + 18
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: listColumn
            x: 8
            y: 6
            width: flick.width - 16
            spacing: 2

            Repeater {
                model: panel.visibleGroups
                delegate: Column {
                    id: groupColumn
                    property var groupData: modelData
                    width: listColumn.width
                    spacing: 2

                    Text {
                        height: 28
                        verticalAlignment: Text.AlignBottom
                        leftPadding: 6
                        text: qsTr(groupColumn.groupData.title)
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.2
                    }

                    Repeater {
                        model: groupColumn.groupData.items
                        delegate: Item {
                            id: toolItem
                            property var itemData: modelData
                            property bool hovered: false
                            property bool dragging: false
                            width: groupColumn.width
                            height: 36
                            opacity: dragging ? 0.4 : 1
                            Behavior on opacity { NumberAnimation { duration: Theme.tFast } }

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.rMd
                                color: toolItem.hovered ? Theme.bgHover : "transparent"
                                border.width: 2
                                border.color: toolItem.hovered ? Theme.strokeBase : "transparent"
                                Behavior on color { ColorAnimation { duration: Theme.tFast } }
                                Rectangle {
                                    width: 2
                                    height: 20
                                    y: 8
                                    radius: 1
                                    color: Theme.brand
                                    visible: toolItem.hovered
                                }
                            }
                            Row {
                                x: 9
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 9
                                AgvIcon {
                                    width: 16
                                    height: 16
                                    y: (parent.height - height) / 2
                                    name: toolItem.itemData.type
                                    color: Theme.brand
                                }
                                Text {
                                    text: qsTr(toolItem.itemData.name)
                                    color: toolItem.hovered ? Theme.fgStrong : Theme.fgBase
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fsSm
                                    font.weight: Font.Medium
                                }
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: "⠿"
                                color: Theme.fgFaint
                                opacity: 0.5
                                font.family: Theme.fontMono
                                font.pixelSize: 11
                            }

                            MouseArea {
                                id: toolMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                preventStealing: true
                                cursorShape: toolItem.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                property point pressScene
                                property bool dragStarted: false

                                onPressed: function(m) {
                                    var p = mapToItem(null, m.x, m.y)
                                    pressScene = Qt.point(p.x, p.y)
                                    dragStarted = false
                                }
                                onPositionChanged: function(m) {
                                    if(!pressed)
                                        return
                                    var p = mapToItem(null, m.x, m.y)
                                    if(!dragStarted && Math.abs(p.x - pressScene.x) + Math.abs(p.y - pressScene.y) > 8){
                                        dragStarted = true
                                        toolItem.dragging = true
                                        toolItem.hovered = false
                                        panel.toolDragStarted(toolItem.itemData.type, toolItem.itemData.name, toolItem.itemData.prefix, p.x, p.y)
                                    }
                                    if(dragStarted)
                                        panel.toolDragMoved(p.x, p.y)
                                }
                                onReleased: function(m) {
                                    var p = mapToItem(null, m.x, m.y)
                                    if(dragStarted)
                                        panel.toolDragFinished(p.x, p.y)
                                    dragStarted = false
                                    toolItem.dragging = false
                                }
                                onCanceled: {
                                    if(dragStarted)
                                        panel.toolDragCanceled()
                                    dragStarted = false
                                    toolItem.dragging = false
                                }
                                onDoubleClicked: panel.addRequested(toolItem.itemData.type, toolItem.itemData.name, toolItem.itemData.prefix, 328, 140)
                            }

                            Keys.onReturnPressed: panel.addRequested(toolItem.itemData.type, toolItem.itemData.name, toolItem.itemData.prefix, 328, 140)
                            Keys.onEnterPressed: panel.addRequested(toolItem.itemData.type, toolItem.itemData.name, toolItem.itemData.prefix, 328, 140)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: foot
        anchors.bottom: parent.bottom
        width: parent.width
        height: 34
        color: "transparent"
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
        Text {
            x: 14
            anchors.verticalCenter: parent.verticalCenter
            text: panel.visibleCount + qsTr(" tools")
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Drag to add")
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
    }
}
