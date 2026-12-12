import QtQuick

// 共享数字输入：34px 行高 + 上下步进按钮，步进取值避免浮点毛刺。
Item {
    id: spin
    property real value: 0
    property real minimum: 0
    property real maximum: 100
    property real step: 1
    property int decimals: 0
    property string suffix: ""
    signal valueEdited(real newValue)

    implicitHeight: 34

    function stepBy(direction) {
        var raw = value + direction * step
        var clamped = Math.max(minimum, Math.min(maximum, raw))
        var result = Math.round(clamped * Math.pow(10, decimals)) / Math.pow(10, decimals)
        if(result !== value){
            value = result
            valueEdited(result)
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.rMd
        color: Theme.bgInput
        border.width: 2
        border.color: spinMouse.containsMouse ? Theme.brand : Theme.strokeBase
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: stepper.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignRight
            text: spin.value.toFixed(spin.decimals) + spin.suffix
            color: Theme.fgStrong
            font.family: Theme.fontMono
            font.pixelSize: Theme.fsSm
            elide: Text.ElideRight
        }
        Item {
            id: stepper
            width: 22
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            AgvIcon {
                id: upIcon
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 4
                width: 10
                height: 10
                name: "chevron-right"
                rotation: -90
                color: upMouse.containsMouse ? Theme.brand : Theme.fgMuted
            }
            AgvIcon {
                id: downIcon
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 4
                width: 10
                height: 10
                name: "chevron-right"
                rotation: 90
                color: downMouse.containsMouse ? Theme.brand : Theme.fgMuted
            }
            MouseArea {
                id: upMouse
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: parent.height / 2
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: spin.stepBy(1)
            }
            MouseArea {
                id: downMouse
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: parent.height / 2
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: spin.stepBy(-1)
            }
        }
        MouseArea {
            id: spinMouse
            anchors.fill: parent
            hoverEnabled: true
            z: -1
        }
    }
}
