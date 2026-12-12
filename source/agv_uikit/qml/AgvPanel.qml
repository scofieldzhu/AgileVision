import QtQuick

// 共享工具面板外壳：42px 纯色标题栏 + 左侧信号条 + 四角圆角内容区。
Item {
    id: panel
    property string title: ""
    property string sideText: ""
    property string eyebrow: ""
    property int headerHeight: 42
    default property alias body: bodyItem.data

    Rectangle {
        anchors.fill: parent
        color: Theme.bgPanel
        border.width: 1
        border.color: Theme.strokeBase
        radius: Theme.rPanel
    }
    Item {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: panel.headerHeight
        clip: true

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
            text: panel.title
            color: Theme.fgStrong
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsSm
            font.weight: Font.Bold
            font.letterSpacing: 0.6
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: panel.sideText.length > 0
            text: panel.sideText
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
    Item {
        id: bodyItem
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 14
        clip: true
    }
    AgvLabel {
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.top: parent.top
        anchors.topMargin: 4
        visible: panel.eyebrow.length > 0
        text: panel.eyebrow
        variant: "section"
    }
}
