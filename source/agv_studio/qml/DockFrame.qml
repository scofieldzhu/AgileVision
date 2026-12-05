import QtQuick

// 结果坞面板：42px 头部 + 编号徽标 + 右侧状态，正文占满剩余高度。
Rectangle {
    id: dock
    property string index: "01"
    property string title: ""
    property string sideText: ""
    property string sideColor: Theme.fgFaint
    property color sideDotColor: "transparent"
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
        height: 42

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
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            text: dock.sideText
            color: dock.sideColor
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

    Item {
        id: contentItem
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true
    }
}
