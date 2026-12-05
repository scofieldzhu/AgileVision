import QtQuick

// 画布工具栏 / 图像工具栏上的文字按钮，28px 高，可选中。
Item {
    id: chip
    property string text: ""
    property bool active: false
    property bool danger: false
    property bool hovered: false
    signal clicked()

    implicitHeight: 28
    implicitWidth: label.implicitWidth + 20
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        radius: Theme.rSm
        color: chip.active ? Theme.bgSelected : (chip.hovered ? Theme.bgHover : "transparent")
        border.width: chip.active ? 2 : 1
        border.color: chip.active ? Theme.alpha(Theme.brand, 0.3) : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.tFast } }
    }
    Text {
        id: label
        anchors.centerIn: parent
        text: chip.text
        color: chip.danger
            ? (chip.hovered ? Theme.danger : Theme.fgMuted)
            : (chip.active ? Theme.brandInk : (chip.hovered ? Theme.brandInk : Theme.fgMuted))
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsXs
        font.weight: Font.Medium
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onEntered: chip.hovered = true
        onExited: chip.hovered = false
        onClicked: chip.clicked()
    }
}
