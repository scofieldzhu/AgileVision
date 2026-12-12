import QtQuick

// 共享切换按钮：按下后保持激活态，再次点击复位；可加入 AgvButtonGroup 实现互斥。
Item {
    id: toggle
    property bool checked: false
    property string text: ""
    property string iconName: ""
    property var group: null
    property bool hovered: false
    signal toggled(bool value)

    implicitHeight: 32
    implicitWidth: Math.max(64, contentRow.implicitWidth + 24)
    opacity: enabled ? 1.0 : 0.45

    Component.onCompleted: {
        if(group && group.register)
            group.register(this)
    }
    Component.onDestruction: {
        if(group && group.unregister)
            group.unregister(this)
    }
    onCheckedChanged: {
        if(checked && group && group.select)
            group.select(this)
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.rMd
        border.width: 2
        border.color: toggle.checked ? Theme.brand : (toggle.hovered ? Theme.brand : Theme.strokeStrong)
        color: toggle.checked ? Theme.alpha(Theme.brand, 0.14) : (toggle.hovered ? Theme.bgHover : Theme.bgPanel)
        Behavior on color { ColorAnimation { duration: Theme.tFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }

        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: 6
            AgvIcon {
                name: toggle.iconName
                visible: toggle.iconName.length > 0
                width: 14
                height: 14
                color: toggle.checked ? Theme.brandInk : Theme.fgStrong
            }
            Text {
                text: toggle.text
                color: toggle.checked ? Theme.brandInk : Theme.fgStrong
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.DemiBold
            }
        }
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onEntered: toggle.hovered = true
            onExited: toggle.hovered = false
            onClicked: {
                toggle.checked = !toggle.checked
                toggle.toggled(toggle.checked)
            }
        }
    }
}
