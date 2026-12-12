import QtQuick

// 侧栏面板外壳：42px 标题栏 + 左侧信号条 + 可折叠为 38px 竖排标题。
Rectangle {
    id: root
    property string title: ""
    property string collapsedTitle: title
    property string sideText: ""
    property bool collapsed: false
    property bool showHeader: true
    property int expandedWidth: 190
    property int collapsedWidth: 38
    property string expandedChevron: "chevron-left"
    property string collapsedChevron: "chevron-right"
    signal collapseClicked()
    default property alias body: contentItem.data

    implicitWidth: collapsed ? collapsedWidth : expandedWidth
    Behavior on implicitWidth { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }

    color: Theme.bgPanel
    border.width: 1
    border.color: Theme.strokeBase
    radius: Theme.rPanel
    clip: true

    Item {
        id: header
        anchors.top: parent.top
        width: parent.width
        height: root.collapsed ? root.height : (root.showHeader ? 42 : 0)
        visible: root.collapsed || root.showHeader

        // 展开态
        Item {
            anchors.fill: parent
            visible: !root.collapsed

            Rectangle {
                x: 10
                y: 11
                width: 3
                height: parent.height - 22
                radius: 2
                color: Theme.brand
            }
            Text {
                x: 18
                anchors.verticalCenter: parent.verticalCenter
                text: root.title
                color: Theme.fgStrong
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.Bold
                font.letterSpacing: 0.6
            }
            Text {
                anchors.right: collapseButton.left
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                visible: root.sideText.length > 0
                text: root.sideText
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
                font.letterSpacing: 0.4
            }
            Rectangle {
                id: collapseButton
                width: 26
                height: 26
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                radius: Theme.rSm
                color: collapseMouse.containsMouse ? Theme.bgSelected : Theme.bgPanel
                border.width: 1
                border.color: collapseMouse.containsMouse ? Theme.brand : Theme.strokeBase
                AgvIcon {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    name: root.expandedChevron
                    color: collapseMouse.containsMouse ? Theme.brand : Theme.fgMuted
                }
                MouseArea {
                    id: collapseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.collapseClicked()
                }
            }
        }

        // 折叠态：竖排字 + 展开按钮
        Item {
            anchors.fill: parent
            visible: root.collapsed

            Rectangle {
                id: expandButton
                width: 26
                height: 26
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 14
                radius: Theme.rSm
                color: expandMouse.containsMouse ? Theme.bgSelected : Theme.bgSubtle
                border.width: 1
                border.color: expandMouse.containsMouse ? Theme.brand : Theme.strokeBase
                AgvIcon {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    name: root.collapsedChevron
                    color: expandMouse.containsMouse ? Theme.brand : Theme.fgMuted
                }
                MouseArea {
                    id: expandMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.collapseClicked()
                }
            }

            Column {
                anchors.top: expandButton.bottom
                anchors.topMargin: 22
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 2
                Repeater {
                    model: root.collapsedTitle.split("")
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData
                        color: Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsXs
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
            visible: !root.collapsed && root.showHeader
        }
    }

    Item {
        id: contentItem
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: !root.collapsed
        clip: true
    }

    // 无宿主标题栏（QML 面板自带标题）时，提供悬浮折叠按钮。
    Rectangle {
        id: floatCollapseButton
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.top: parent.top
        anchors.topMargin: 8
        width: 26
        height: 26
        radius: Theme.rSm
        z: 2
        visible: !root.collapsed && !root.showHeader
        color: floatCollapseMouse.containsMouse ? Theme.bgSelected : Theme.bgPanel
        border.width: 1
        border.color: floatCollapseMouse.containsMouse ? Theme.brand : Theme.strokeBase
        AgvIcon {
            anchors.centerIn: parent
            width: 10
            height: 10
            name: root.expandedChevron
            color: floatCollapseMouse.containsMouse ? Theme.brand : Theme.fgMuted
        }
        MouseArea {
            id: floatCollapseMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.collapseClicked()
        }
    }
}
