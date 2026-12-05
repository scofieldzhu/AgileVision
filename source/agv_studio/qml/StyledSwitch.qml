import QtQuick

// 34×18 开关，开启时青色轨道 + 10px 光晕。
Item {
    id: control
    property bool checked: false
    signal toggled(bool value)

    implicitWidth: 34
    implicitHeight: 18

    Rectangle {
        id: track
        anchors.fill: parent
        radius: 9
        color: control.checked ? Theme.brand : Theme.strokeStrong
        Behavior on color { ColorAnimation { duration: Theme.tBase } }
        Rectangle {
            width: 14
            height: 14
            radius: 7
            y: 2
            x: control.checked ? parent.width - width - 2 : 2
            color: "#FFFFFF"
            Behavior on x { NumberAnimation { duration: Theme.tBase; easing.type: Easing.OutCubic } }
        }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: 12
        color: "transparent"
        border.width: 1
        border.color: Theme.brand
        opacity: control.checked ? 0.28 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.tBase } }
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: control.toggled(!control.checked)
    }
}
