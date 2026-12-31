import QtQuick
import QtQuick.Controls
import AgvUiKit 1.0

// 用户界面编辑控件工具栏：背景色 + 8 类控件 + 层级 / 删除 + 缩放 / 设置。
// 按钮顺序与 CKVisionBuilder 手册 2.4.1 完全一致。
Rectangle {
    id: toolbar
    height: UiEditorStyle.toolbarHeight
    color: Theme.bgSubtle
    border.width: 0

    property string drawType: ""
    property real zoom: 1.0
    property bool hasSelection: false
    property color screenColor: UiEditorStyle.screenLightBg

    signal backgroundClicked()
    signal addToolClicked(string type)
    signal bringFrontClicked()
    signal sendBackClicked()
    signal deleteClicked()
    signal fitClicked()
    signal settingsClicked()

    readonly property var toolTypes: [
        "image", "image3d", "startButton", "messageButton",
        "toolButton", "numberText", "statusText", "group"
    ]

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 2
        color: Theme.strokeBase
    }

    Row {
        x: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 5

        // 运行画面背景色
        UiToolButton {
            width: 84
            label: qsTr("Background")
            iconName: ""
            swatchColor: toolbar.screenColor
            onClicked: toolbar.backgroundClicked()
        }
        UiDivider {}

        Repeater {
            model: toolbar.toolTypes
            UiToolButton {
                label: UiEditorStyle.toolLabel(modelData)
                iconName: UiEditorStyle.controlMeta(modelData).icon
                active: toolbar.drawType === modelData
                onClicked: toolbar.addToolClicked(modelData)
            }
        }
        UiDivider {}

        UiToolButton {
            width: 34
            iconName: "first"
            iconRotation: -90
            enabled: toolbar.hasSelection
            tooltip: qsTr("Bring to Front")
            onClicked: toolbar.bringFrontClicked()
        }
        UiToolButton {
            width: 34
            iconName: "last"
            iconRotation: -90
            enabled: toolbar.hasSelection
            tooltip: qsTr("Send to Back")
            onClicked: toolbar.sendBackClicked()
        }
        UiToolButton {
            width: 34
            iconName: "cross"
            iconColor: Theme.danger
            enabled: toolbar.hasSelection
            tooltip: qsTr("Delete Control")
            onClicked: toolbar.deleteClicked()
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Zoom")
            color: Theme.fgFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        Rectangle {
            width: 46
            height: 28
            radius: Theme.rSm
            color: Theme.bgInput
            border.width: 1
            border.color: Theme.strokeBase
            Text {
                anchors.centerIn: parent
                text: Math.round(toolbar.zoom * 100) + "%"
                color: Theme.fgBase
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        UiToolButton {
            width: 30
            iconName: "fit"
            tooltip: qsTr("Fit")
            onClicked: toolbar.fitClicked()
        }
        UiToolButton {
            label: qsTr("Settings")
            iconName: "grid"
            enabled: toolbar.hasSelection
            onClicked: toolbar.settingsClicked()
        }
    }

    component UiDivider: Rectangle {
        width: 2
        height: 24
        color: Theme.strokeBase
        anchors.verticalCenter: parent.verticalCenter
    }

    component UiToolButton: Item {
        id: btn
        property string label: ""
        property string iconName: ""
        property string tooltip: ""
        property bool active: false
        property real iconRotation: 0
        property color iconColor: Theme.brand
        property color swatchColor: "transparent"
        signal clicked()

        width: label.length > 0 ? (iconName.length > 0 ? 96 : 84) : 34
        height: 34

        Rectangle {
            anchors.fill: parent
            radius: Theme.rMd
            color: btn.active ? Theme.brandTint : (btnMouse.containsMouse ? Theme.bgHover : Theme.bgPanel)
            border.width: 2
            border.color: btn.active ? Theme.brand : (btnMouse.containsMouse ? Theme.strokeStrong : Theme.strokeBase)
            opacity: btn.enabled ? 1 : 0.45
        }
        Row {
            anchors.centerIn: parent
            spacing: 5
            Rectangle {
                visible: btn.iconName.length === 0 && btn.label.length > 0
                width: 15
                height: 15
                radius: 3
                color: btn.swatchColor
                border.width: 1
                border.color: Theme.strokeStrong
            }
            AgvIcon {
                visible: btn.iconName.length > 0
                width: 15
                height: 15
                name: btn.iconName
                rotation: btn.iconRotation
                color: btn.active ? Theme.brandInk : btn.iconColor
            }
            Text {
                visible: btn.label.length > 0
                text: btn.label
                color: btn.active ? Theme.brandInk : (btnMouse.containsMouse ? Theme.fgStrong : Theme.fgBase)
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsXs
                font.weight: btn.active ? Font.DemiBold : Font.Medium
            }
        }
        MouseArea {
            id: btnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.clicked()
        }
        ToolTip {
            visible: btn.tooltip.length > 0 && btnMouse.containsMouse
            text: btn.tooltip
            delay: 450
        }
    }
}
