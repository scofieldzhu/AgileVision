import QtQuick

// 03 · 最近帧：5 列结果表，最新一帧置顶。
DockFrame {
    id: dock
    index: "03"
    title: "最近帧"

    readonly property int okCount: {
        var n = 0
        for(var i = 0; i < studio.history.length; ++i)
            if(studio.history[i].ok) n++
        return n
    }
    readonly property int ngCount: studio.history.length - okCount
    sideText: "OK " + okCount + " · NG " + ngCount

    ListModel { id: historyModel }

    function syncHistory() {
        historyModel.clear()
        var rows = studio.history
        for(var i = 0; i < rows.length; ++i)
            historyModel.append(rows[i])
    }
    Component.onCompleted: syncHistory()
    Connections {
        target: studio
        function onHistoryChanged() { dock.syncHistory() }
    }

    Item {
        id: headerRow
        width: parent.width
        height: 30
        Rectangle {
            anchors.fill: parent
            color: Theme.bgSubtle
        }
        Text { x: 12; anchors.verticalCenter: parent.verticalCenter; text: "帧"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
        Text { x: 72; anchors.verticalCenter: parent.verticalCenter; text: "结果"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
        Text { x: 134; anchors.verticalCenter: parent.verticalCenter; text: "得分"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
        Text { x: 202; anchors.verticalCenter: parent.verticalCenter; text: "缺陷"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
        Text { anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; text: "耗时"; color: Theme.fgFaint; font.family: Theme.fontMono; font.pixelSize: Theme.fs2xs }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.strokeBase }
    }

    Flickable {
        anchors.top: headerRow.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: rowsColumn.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: rowsColumn
            width: parent.width
            Repeater {
                model: historyModel
                Item {
                    width: rowsColumn.width
                    height: 34
                    property bool hovered: false
                    Rectangle {
                        anchors.fill: parent
                        color: model.ok ? (hovered ? Theme.bgHover : "transparent") : Theme.dangerTint
                        opacity: model.ok ? 0.6 : 1.0
                    }
                    Rectangle {
                        anchors.fill: parent
                        color: Theme.brandTint
                        opacity: 0
                    }
                    Text {
                        x: 12
                        anchors.verticalCenter: parent.verticalCenter
                        text: model.frame
                        color: Theme.fgBase
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsXs
                    }
                    Rectangle {
                        x: 72
                        anchors.verticalCenter: parent.verticalCenter
                        width: 40
                        height: 20
                        radius: Theme.rSm
                        color: model.ok ? Theme.successTint : Theme.dangerTint
                        Text {
                            anchors.centerIn: parent
                            text: model.ok ? "OK" : "NG"
                            color: model.ok ? Theme.success : Theme.danger
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fs2xs
                            font.weight: Font.Bold
                        }
                    }
                    Text { x: 134; anchors.verticalCenter: parent.verticalCenter; text: model.score; color: Theme.fgBase; font.family: Theme.fontMono; font.pixelSize: Theme.fsXs }
                    Text { x: 202; anchors.verticalCenter: parent.verticalCenter; text: model.defects; color: model.ok ? Theme.fgBase : Theme.danger; font.family: Theme.fontMono; font.pixelSize: Theme.fsXs }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        text: model.time
                        color: Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsXs
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.strokeSubtle }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        onEntered: parent.hovered = true
                        onExited: parent.hovered = false
                    }
                }
            }
        }
    }
}
