import QtQuick
import QtQuick.Controls

// 下拉选择：与输入框同规格描边，弹出层用面板底色 + 2px 边框。
Item {
    id: combo
    property var options: []
    property string value: ""
    signal selected(string value)

    implicitHeight: 34

    Rectangle {
        id: surface
        anchors.fill: parent
        radius: Theme.rMd
        color: Theme.bgInput
        border.width: 2
        border.color: comboMouse.containsMouse ? Theme.brand : Theme.strokeBase
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: chevron.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr(combo.value)
            color: Theme.fgStrong
            font.family: Theme.fontMono
            font.pixelSize: Theme.fsSm
            elide: Text.ElideRight
        }
        AgvIcon {
            id: chevron
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            width: 9
            height: 9
            name: "chevron-right"
            rotation: 90
            color: Theme.fgMuted
        }
        MouseArea {
            id: comboMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: popup.opened ? popup.close() : popup.open()
        }
    }

    Popup {
        id: popup
        x: 0
        y: combo.height + 4
        width: combo.width
        padding: 6
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: Theme.bgPanel
            border.width: 2
            border.color: Theme.strokeBase
            radius: Theme.rLg
        }
        contentItem: Column {
            spacing: 2
            Repeater {
                model: combo.options
                Rectangle {
                    width: popup.availableWidth
                    height: 30
                    radius: 5
                    color: optionMouse.containsMouse || modelData === combo.value ? Theme.bgSelected : "transparent"
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr(modelData)
                        color: modelData === combo.value ? Theme.brandInk : Theme.fgBase
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsSm
                    }
                    MouseArea {
                        id: optionMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            combo.value = modelData
                            combo.selected(modelData)
                            popup.close()
                        }
                    }
                }
            }
        }
    }
}
