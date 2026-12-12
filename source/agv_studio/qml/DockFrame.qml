import QtQuick
import AgvUiKit 1.0

// 结果坞面板：42px 头部 + 编号徽标 + 右侧状态；可折叠为 38px 竖排标题（本帧判定）。
Rectangle {
    id: dock
    property string index: "01"
    property string title: ""
    property string sideText: ""
    property color sideColor: Theme.fgFaint
    property color sideDotColor: "transparent"
    property bool collapsible: false
    property bool collapsed: false
    property string collapsedTitle: title
    signal collapseClicked()
    default property alias body: contentItem.data

    color: Theme.bgPanel
    border.width: 1
    border.color: Theme.strokeBase
    radius: Theme.rPanel
    clip: true

    Item {
        id: header
        anchors.top: parent.top
        width: parent.width
        height: dock.collapsed ? dock.height : 42

        Item {
            anchors.fill: parent
            visible: !dock.collapsed

            Rectangle {
                id: indexBadge
                x: 14
                anchors.verticalCenter: parent.verticalCenter
                width: 22
                height: 20
                radius: 4
                color: Theme.accent
                Text {
                    anchors.centerIn: parent
                    text: dock.index
                    color: Theme.fgOnPrimary
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fs2xs
                    font.weight: Font.Bold
                }
            }
            Text {
                anchors.left: indexBadge.right
                anchors.leftMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: dock.title
                color: Theme.fgStrong
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.Bold
                font.letterSpacing: 0.6
            }
            Rectangle {
                anchors.right: sideLabel.left
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                visible: dock.sideDotColor.a > 0
                width: 6
                height: 6
                radius: 3
                color: dock.sideDotColor
            }
            Text {
                id: sideLabel
                anchors.right: parent.right
                anchors.rightMargin: dock.collapsible ? 44 : 14
                anchors.verticalCenter: parent.verticalCenter
                text: dock.sideText
                color: dock.sideColor
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
                font.letterSpacing: 0.4
            }

            Rectangle {
                id: collapseButton
                visible: dock.collapsible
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
                    name: "chevron-right"
                    color: collapseMouse.containsMouse ? Theme.brand : Theme.fgMuted
                }
                MouseArea {
                    id: collapseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: dock.collapseClicked()
                }
            }
        }

        Item {
            anchors.fill: parent
            visible: dock.collapsed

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
                    name: "chevron-left"
                    color: expandMouse.containsMouse ? Theme.brand : Theme.fgMuted
                }
                MouseArea {
                    id: expandMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: dock.collapseClicked()
                }
            }
            Column {
                anchors.top: expandButton.bottom
                anchors.topMargin: 22
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 2
                Repeater {
                    model: dock.collapsedTitle.split("")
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
            visible: !dock.collapsed
        }
    }

    Item {
        id: contentItem
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: !dock.collapsed
        clip: true
    }
}
