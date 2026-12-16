import QtQuick

// 共享按钮：2px 描边 / 6px 圆角 / 32px 高；danger 与 running 为同义信号态。
Item {
    id: button
    property string text: ""
    property string iconName: ""
    property string variant: "default"   // default | primary | danger | running | accent | ghost
    property bool iconOnly: false
    property bool hovered: false
    property bool pressed: false
    signal clicked()

    implicitHeight: 32
    implicitWidth: iconOnly ? 32 : Math.max((variant === "primary" || variant === "accent") ? 92 : 0, contentRow.implicitWidth + 26)
    opacity: enabled ? 1.0 : 0.45

    Rectangle {
        id: surface
        anchors.fill: parent
        radius: Theme.rMd
        border.width: 2
        border.color: {
            if(button.variant === "primary")
                return Theme.brand
            if(button.variant === "accent")
                return Theme.accent
            if((button.variant === "running" || button.variant === "danger"))
                return Theme.danger
            if(button.variant === "ghost")
                return "transparent"
            return button.hovered ? Theme.brand : Theme.strokeStrong
        }
        color: {
            if(button.variant === "primary")
                return button.pressed ? Theme.brandActive : (button.hovered ? Theme.brandHover : Theme.brand)
            if(button.variant === "accent")
                return button.pressed ? Theme.accent : (button.hovered ? Qt.lighter(Theme.accent, 1.18) : Theme.accent)
            if((button.variant === "running" || button.variant === "danger"))
                return Theme.danger
            if(button.variant === "ghost")
                return button.hovered ? Theme.bgHover : "transparent"
            return button.hovered ? Theme.bgHover : Theme.bgPanel
        }
        Behavior on color { ColorAnimation { duration: Theme.tFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }

        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: 6
            AgvIcon {
                name: button.iconName
                visible: button.iconName.length > 0
                width: 14
                height: 14
                y: (contentRow.height - height) / 2
                color: {
                    if(button.variant === "primary")
                        return Theme.fgOnPrimary
                    if(button.variant === "accent")
                        return Theme.fgOnSignal
                    if((button.variant === "running" || button.variant === "danger"))
                        return Theme.fgOnSignal
                    return button.hovered ? Theme.brandInk : Theme.fgStrong
                }
            }
            Text {
                visible: !button.iconOnly && button.text.length > 0
                y: (contentRow.height - height) / 2
                text: button.text
                color: {
                    if(button.variant === "primary")
                        return Theme.fgOnPrimary
                    if(button.variant === "accent")
                        return Theme.fgOnSignal
                    if((button.variant === "running" || button.variant === "danger"))
                        return Theme.fgOnSignal
                    return button.hovered ? Theme.brandInk : Theme.fgStrong
                }
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.DemiBold
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onEntered: button.hovered = true
            onExited: button.hovered = false
            onPressed: button.pressed = true
            onReleased: button.pressed = false
            onClicked: button.clicked()
        }
    }
}
