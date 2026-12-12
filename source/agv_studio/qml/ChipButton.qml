import QtQuick
import AgvUiKit 1.0

// 画布工具栏 / 图像工具栏上的文字按钮，28px 高，可选中，可带图标。
Item {
    id: chip
    property string text: ""
    property string iconName: ""
    property bool active: false
    property bool danger: false
    property bool bordered: false
    property bool hovered: false
    signal clicked()

    implicitHeight: 28
    implicitWidth: content.implicitWidth + 20
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        radius: Theme.rSm
        color: chip.active ? Theme.bgSelected : (chip.hovered ? Theme.bgHover : (chip.bordered ? Theme.bgSubtle : "transparent"))
        border.width: chip.active ? 2 : (chip.bordered ? 1 : 0)
        border.color: chip.active ? Theme.alpha(Theme.brand, 0.3) : (chip.bordered ? Theme.strokeSubtle : "transparent")
        Behavior on color { ColorAnimation { duration: Theme.tFast } }
    }
    Row {
        id: content
        anchors.centerIn: parent
        spacing: 5
        AgvIcon {
            visible: chip.iconName.length > 0
            width: 13
            height: 13
            y: (content.height - height) / 2
            name: chip.iconName
            color: chip.danger
                ? (chip.hovered ? Theme.danger : Theme.fgMuted)
                : (chip.active || chip.hovered ? Theme.brand : Theme.fgMuted)
        }
        Text {
            id: label
            y: (content.height - height) / 2
            text: chip.text
            color: chip.danger
                ? (chip.hovered ? Theme.danger : Theme.fgMuted)
                : (chip.active ? Theme.brandInk : (chip.hovered ? Theme.brandInk : Theme.fgMuted))
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsXs
            font.weight: Font.Medium
        }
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
