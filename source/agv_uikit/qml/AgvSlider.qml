import QtQuick

// 共享仪器滑块：4px 轨道 + 青色已选段 + 14px 手柄；showValue 可显示数值。
Item {
    id: slider
    property real value: 0
    property real minimum: 0
    property real maximum: 1
    property real step: 1
    property int decimals: 0
    property string suffix: ""
    property bool showValue: false
    signal valueEdited(real value)

    implicitHeight: 32
    readonly property real span: Math.max(0.000001, maximum - minimum)
    readonly property real ratio: Math.max(0, Math.min(1, (value - minimum) / span))

    function snap(raw) {
        var stepped = Math.round((raw - minimum) / step) * step + minimum
        var clamped = Math.max(minimum, Math.min(maximum, stepped))
        return Math.round(clamped * Math.pow(10, decimals)) / Math.pow(10, decimals)
    }

    Rectangle {
        id: track
        x: 0
        width: parent.width - (slider.showValue ? 56 : 0)
        height: 4
        radius: 2
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.strokeBase
    }
    Rectangle {
        width: track.width * slider.ratio
        height: 4
        radius: 2
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.brand
    }
    Rectangle {
        width: 14
        height: 14
        radius: 7
        x: Math.max(0, Math.min(track.width - width, track.width * slider.ratio - width / 2))
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.brand
        border.width: 2
        border.color: Theme.bgPanel
    }
    Text {
        id: valueText
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 48
        visible: slider.showValue
        horizontalAlignment: Text.AlignRight
        text: slider.value.toFixed(slider.decimals) + slider.suffix
        color: Theme.fgStrong
        font.family: Theme.fontMono
        font.pixelSize: Theme.fsSm
    }
    MouseArea {
        anchors.fill: parent
        anchors.topMargin: 4
        anchors.bottomMargin: 4
        cursorShape: Qt.PointingHandCursor
        onPressed: update(mouse.x)
        onPositionChanged: if(pressed) update(mouse.x)
        onWheel: function(wheel) {
            var next = slider.snap(slider.value + (wheel.angleDelta.y > 0 ? slider.step : -slider.step))
            slider.value = next
            slider.valueEdited(next)
        }
        function update(px) {
            var next = slider.snap(slider.minimum + (px / Math.max(1, track.width)) * slider.span)
            slider.value = next
            slider.valueEdited(next)
        }
    }
}
